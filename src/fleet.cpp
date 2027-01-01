#include "wi/fleet.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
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
        const double ex=xx-x,ey=yy-y,len=ex*ex+ey*ey;
        const double f=len?std::clamp(-(ex*x+ey*y)/len,0.,1.):0.;
        const double u=x+ex*f,v=y+ey*f;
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
    owner(w*h,-1),taken(w*h,0),doors(w*h,0) {
    queue.reserve(w*h);
}

void Fleet::enlist(Point p,Kind type) {
    if (p.x<0 || p.y<0 || !field.open(p.x/32,p.y/32)) throw std::logic_error("Atlas roster");
    cars.push_back({p,p,type,0}); peer.push_back(-1); seats.push_back(id(p));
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

void Fleet::dispatch(const std::vector<Request>& batch,Pullout& pullout,Queues policy,std::span<const int> fixed) {
    if (!fixed.empty() && fixed.size()!=std::size_t(w*h)) throw std::invalid_argument("Atlas terrain mask");
    queues=policy;
    if (batch.size()!=cars.size() || !live.empty())
        throw std::logic_error("Atlas dispatch requires a fresh roster");
    using Key=std::tuple<int,int,int,int,int,bool>;
    std::map<Key,int> groups;
    live=batch;
    fresh.assign(cars.size(),0);
    rolling.assign(cars.size(),0); course.assign(cars.size(),0);
    for (int i=0;i<int(cars.size());++i) {
        auto& a=cars[i];
        const auto& r=live[i];
        if (r.goal< -1 || r.goal>=w*h || r.reach<0 || r.reach>16 ||
            r.width<1 || r.width>w || r.height<1 || r.height>h)
            throw std::invalid_argument("Atlas order");
        if (r.press<0 || r.press>hold || (r.soft && r.goal>=0)) throw std::invalid_argument("Atlas claim");
        if (r.speed<1 || r.speed>256) throw std::invalid_argument("Atlas motion");
        if (r.motion.duration) {
            a.end=r.to; a.motion=r.motion;
            if (a.motion.remaining()<=0 || !a.moving()) throw std::logic_error("Invalid committed leg");
        }
        Key key{r.goal,r.reach,r.width,r.height,r.team,r.visitor};
        const int g=groups.emplace(key,int(groups.size())).first->second;
        if (g>=int(orders.size())) {
            auto& o=orders.emplace_back();
            o.bay.resize(w*h); o.step.resize(w*h); o.distance.resize(w*h);
        }
        orders[g].goal=r.goal; a.group=g; a.wait=r.waited;
    }
    for (int i=0;i<int(cars.size());++i) enter(i,seats[i]);
    strength.assign(orders.size(),0); places.assign(orders.size(),{});
    lead.assign(orders.size(),inf);
    pressed.assign(cars.size(),0); claim.assign(w*h,-1);
    for (int i=0;i<int(cars.size());++i) {
        const int g=cars[i].group;
        ++strength[g]; lead[g]=std::min(lead[g],i);
        if (!cars[i].moving()) orders[g].longestWait=std::max(orders[g].longestWait,cars[i].wait);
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
        const auto [goal,r,bw,bh,side,visitor]=key;
        o.crowd=!r && goal>=0 && strength[g]>1;
        if (!r || goal<0) continue;
        // All valid firing, harvesting or capture positions are equivalent.
        std::fill(o.bay.begin(),o.bay.end(),static_cast<unsigned char>(0));
        const int x=goal%w,y=goal/w;
        for (int j=y-r;j<y+bh+r;++j) for (int i=x-r;i<x+bw+r;++i) {
            if (!field.open(i,j)) continue;
            if (square(i-std::clamp(i,x,x+bw-1))+square(j-std::clamp(j,y,y+bh-1))<=r*r+r)
                o.bay[j*w+i]=1;
        }
    }
    if (queues==Queues::flow) for (int g=0;g<int(orders.size());++g) {
        auto& o=orders[g];
        if (o.crowd && o.longestWait>=2*overdue) o.singleFile=needsSingleFile(g,fixed);
    }
    if (pullout.member>=0 && pullout.member<int(cars.size()) &&
        live[pullout.member].goal>=0) {
        yielding=pullout.member; escape=pullout.path;
    }
    plan();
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
    const int k=seats[i];
    return o.bay[k] && (!o.crowd || o.rest[k]<=o.distance[k] || !deeper(o,k,o.step[k]));
}

bool Fleet::parked(int i) const {
    const auto& a=cars.at(i);
    return !a.moving() && orders[a.group].bay[seats[i]]!=0 && a.start==pos(seats[i]);
}

void Fleet::buildBays() {
    auto gap=[&](int k) {
        const int x=k%w,y=k/w;
        return (!ground.open(x-1,y) && !ground.open(x+1,y)) || (!ground.open(x,y-1) && !ground.open(x,y+1));
    };
    std::vector<int> spareRoom;
    std::fill(taken.begin(),taken.end(),static_cast<unsigned char>(0));
    for (int i=0;i<int(cars.size());++i) if (orders[cars[i].group].goal<0) taken[seats[i]]=1;
    for (int g=0;g<int(orders.size());++g) {
        auto& o=orders[g];
        std::fill(o.bay.begin(),o.bay.end(),static_cast<unsigned char>(0));
        if (o.goal<0 || !field.open(o.goal%w,o.goal/w)) continue;
        // Coming within reach of a place does not book it.
        if (live[lead[g]].reach) continue;
        int left=int(std::count_if(cars.begin(),cars.end(),[g](const auto& a){return a.group==g;}));
        std::fill(o.distance.begin(),o.distance.end(),inf);
        queue.clear(); queue.push_back(o.goal); o.distance[o.goal]=0;
        spareRoom.clear();
        for (std::size_t i=0;i<queue.size() && left;++i) {
            int k=queue[i];
            if (!taken[k]) {
                // A group leaves doorsteps and one-lane gaps free.
                if ((strength[g]>1 || k!=o.goal) && (doors[k] || gap(k))) spareRoom.push_back(k);
                else { o.bay[k]=1; taken[k]=1; --left; }
            }
            adjacent(field,k,[&](int v) {
                if (o.distance[v]==inf) {
                    o.distance[v]=o.distance[k]+1;
                    queue.push_back(v);
                }
            });
        }
        // Unless there is nowhere else.
        for (int k:spareRoom) if (left) { o.bay[k]=1; taken[k]=1; --left; }
    }
}

// Does anybody in this group have a decision to make now?
bool Fleet::waiting(int g) const {
    for (int i=0;i<int(cars.size());++i) if (cars[i].group==g) {
        const auto& a=cars[i];
        if (!a.moving() || live[i].turned || a.motion.remaining()<=2*a.motion.exit+3) return true;
    }
    return false;
}

// Build a shared descent field from unclaimed places. A place vacated in
// this round is eligible again on the next one. Idle obstacles are hard.
void Fleet::wave(Order& o) {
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
    // A short queue can be followed normally. Once it stalls, charge for
    // entering occupied tiles even inside the same formation. An alternative
    // lane can then descend around the jam instead of feeding its tail.
    const bool jam=queues!=Queues::original && !o.singleFile && o.longestWait>=2*overdue;
    int seeking=0;
    for (int i=0;i<int(cars.size());++i) {
        const auto& a=cars[i];
        const bool own=&orders[a.group]==&o;
        if (own) for (int k:{seats[i],id(a.end)}) if (!awaited[k]) { awaited[k]=1; ++seeking; }
        if (a.moving()) {
            if (jam && !own) toll[id(a.end)]=std::max<unsigned char>(toll[id(a.end)],3);
            continue;
        }
        if (jam && a.wait>=patience) toll[seats[i]]=9;
        else if (!own) toll[seats[i]]=orders[a.group].goal<0?9:3;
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
        int vacancies=strength[&o-orders.data()],deepest=0;
        for (std::size_t i=0;i<queue.size() && vacancies;++i) {
            const int k=queue[i];
            if (o.bay[k]) { --vacancies; deepest=depth[k]; }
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
}

bool Fleet::reserve(int i,int k,Point to) {
    Body& a=cars[i];
    const auto& r=live[i];
    if (a.moving() || a.start==to || taken[k] || separation(a.start,to)>square(32*a.range()) ||
        !ground.clear(a.start,to,a.radius())) return false;
    if (claim[k]>=0 && claim[k]!=a.group && senior(claim[k],a.group)) return false;
    // A leg can cross a one-tile opening without ever ending there. Leave
    // an actual gap for the oldest blocked unit, while allowing traffic
    // that is already in the opening to finish clearing it.
    if (gate>=0 && i!=firstInLine) {
        const Point at=pos(gate);
        const Body stop{at,at,cars[firstInLine].kind,0};
        if (separation(a.start,at)>=square(a.radius()+stop.radius()+1) &&
            !safePair(Body{a.start,to,a.kind,0},stop)) return false;
    }
    // Two parked owners never share a cell, however small they are.
    if (owner[k]>=0 && owner[k]!=i && !cars[owner[k]].moving()) return false;
    // Every leg ends in a full stop and is normally replaced before its
    // brakes come on. Sharp turns take speed off, reversing all of it.
    const int units=int(std::lround(length(a.start,to)*8));
    const int pull=std::array{1,1,2,2}[int(a.kind)];
    int entry=pull,exit=pull;
    if (rolling[i]) {
        const double direction=std::atan2(double(to.y-a.start.y),double(to.x-a.start.x));
        const double bend=std::abs(std::remainder(direction-course[i],tau));
        entry=bend<tau/7?0:bend<tau/3.5?(pull+1)/2:2*pull;
    }
    if (units<(entry+exit)*r.speed) { entry=std::min(entry,1); exit=1; }
    a.motion={std::max(4,(units-r.carry+r.speed-1)/r.speed+entry+exit),0,entry,exit};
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
    if (owner[k]>=0 && owner[k]!=i) ++follows;
    taken[k]=1; fresh[i]=1;
    return true;
}

// Legs are renewed shortly before the brakes would come on, or at once when
// the order has changed. A driver about to park is left alone.
bool Fleet::due(int i) const {
    const auto& a=cars[i];
    const auto& r=live[i];
    if (!a.moving()) return false;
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
    const int start=seats[i];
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

// Move an internal vacancy through a chain of settled allies. In a shared
// order the slots are interchangeable. Every hop descends toward the hole.
bool Fleet::shift(int g,int car) {
    const auto& o=orders[g];
    const bool independent=car>=0;
    if (!independent) {
        for (int i:priority) if (cars[i].group==g) { car=i; break; }
    }
    if (car<0) return false;
    int k=seats[car];
    std::vector<int> path;
    // A place may be left again only to let somebody in who has been standing
    // outside for long. Then any gap on the way to a free place will do.
    const bool late=independent && cars[car].wait>=overdue && !o.bay[seats[car]];
    while (o.step[k]!=k) {
        if (late && owner[k]<0) break;
        if (independent && (taken[k] || owner[k]<0 || cars[owner[k]].moving() ||
            (cars[owner[k]].group!=g && !pushable(owner[k],g)))) return false;
        if (!late && !deeper(o,k,o.step[k])) return false;
        path.push_back(k); k=o.step[k];
    }
    if (independent && (taken[k] || owner[k]>=0)) return false;
    bool moved=false;
    for (auto it=path.rbegin();it!=path.rend();++it) {
        int j=owner[*it];
        // An idle ally standing among them moves along with the rest.
        if (j>=0 && (cars[j].group==g || (independent && pushable(j,g))) && reserve(j,o.step[*it])) {
            ++yields; moved=true;
        }
    }
    return moved;
}

// In a mutual standstill clear one opposing vehicle off the oldest
// blocked driver's approach. Back up as many cells as the pullout needs.
bool Fleet::passing(bool stalledTrucks) {
    if (yielding>=0 && !escape.empty()) {
        if (reserve(yielding,escape.back())) { escape.pop_back(); ++yields; return true; }
        escape.clear();
    }
    yielding=-1;
    std::vector<unsigned char> marked(w*h);
    std::vector<int> back(w*h);
    for (int i:priority) {
        const auto& a=cars[i];
        auto& o=orders[a.group];
        if (stalledTrucks && (a.kind!=Kind::miner || a.moving() || a.wait<100)) continue;
        int k=seats[i];
        if (o.distance[k]==inf || o.bay[k]) continue;
        int blocker=-1;
        std::fill(marked.begin(),marked.end(),static_cast<unsigned char>(0));
        for (;;) {
            marked[k]=1;
            int j=owner[k];
            if (j>=0 && !cars[j].moving() && cars[j].group!=a.group && blocker<0 && orders[cars[j].group].goal>=0 &&
                (!stalledTrucks || (cars[j].kind==Kind::miner && live[i].team==live[j].team))) blocker=j;
            if (o.step[k]==k) break;
            k=o.step[k];
        }
        if (blocker<0) continue;
        const int start=seats[blocker];
        std::fill(back.begin(),back.end(),-1);
        queue.clear(); queue.push_back(start); back[start]=start;
        for (std::size_t j=0;j<queue.size();++j) {
            int v=queue[j];
            if (!marked[v]) {
                for (;v!=start;v=back[v]) escape.push_back(v);
                yielding=blocker;
                if (reserve(blocker,escape.back())) { escape.pop_back(); ++yields; return true; }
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
    // Keep the winning direction stable until opposing columns have
    // crossed. Changing it every time the oldest vehicle advances
    // reverses the flow repeatedly at a single-tile gate.
    return a!=b?a:lead[g]<lead[other];
}

bool Fleet::pushable(int j,int g) const {
    const auto& a=cars[j];
    if (a.moving() || a.group==g) return false;
    if (orders[a.group].goal<0) return live[j].soft && live[j].team==live[lead[g]].team;
    // Settled cars wait only for their own stragglers. Holding the road
    // against everyone else would stop those stragglers from arriving.
    return senior(g,a.group) || orders[a.group].bay[seats[j]];
}

// A waiting column cannot bypass a passage if every route to its goal
// includes a one-cell neck. In that case keep the original Atlas claim
// order: repeated turns at the gate cost both directions a full stop.
// Test fixed terrain, not other drivers, and only for delayed formations.
bool Fleet::needsSingleFile(int group,std::span<const int> fixed) {
    const auto& o=orders[group];
    // In a mixed convoy faster drivers repeatedly catch and overtake slower
    // ones. Only those columns need a stable file. At uniform speed keep
    // age-based priority, otherwise an entire opposite column waits its turn.
    const int pace=live[lead[group]].speed;
    bool mixed=false;
    for (int i=0;i<int(cars.size());++i) if (cars[i].group==group && live[i].speed!=pace) {
        mixed=true; break;
    }
    if (!mixed) return false;
    // Ignore temporary obstructions. A narrow factory entrance or a dead
    // end must not suspend relief for an entire formation. Cardinal flood
    // suffices for connectivity because Atlas forbids cutting corners.
    auto open=[&](int x,int y) {
        if (x<0 || y<0 || x>=w || y>=h) return false;
        return fixed.empty()?ground.open(x,y):fixed[y*w+x]==0;
    };
    if (!open(o.goal%w,o.goal/w)) return false;
    std::vector<unsigned char> seen(w*h);
    queue.clear();
    queue.push_back(o.goal);
    seen[o.goal]=1;
    bool neck=false;
    for (std::size_t n=0;n<queue.size();++n) {
        const int k=queue[n],x=k%w,y=k/w;
        const bool pass[]{open(x+1,y),open(x,y+1),open(x-1,y),open(x,y-1)};
        if (pass[0]==pass[2] && pass[1]==pass[3] && pass[0]!=pass[1]) {
            if (k==o.goal) return false;
            neck=true;
            continue;
        }
        for (int d=0;d<4;++d) if (pass[d]) {
            const int v=k+dx[d]+w*dy[d];
            if (!seen[v]) { seen[v]=1; queue.push_back(v); }
        }
    }
    if (!neck) return false;
    for (int i=0;i<int(cars.size());++i) if (cars[i].group==group && !seen[seats[i]] &&
        !o.bay[seats[i]] && cars[i].wait>=2*overdue) return true;
    return false;
}

bool Fleet::relief(int i) const {
    return queues!=Queues::original && cars[i].wait>=starved && !orders[cars[i].group].singleFile;
}

void Fleet::claimLanes() {
    for (int i:priority) if (pressed[i]>0 || relief(i)) {
        const int g=cars[i].group;
        const auto& o=orders[g];
        int k=seats[i];
        if (o.goal<0 || o.distance[k]==inf) continue;
        if (gate<0 && relief(i) && o.step[k]!=k) {
            firstInLine=i;
            gate=o.step[k];
        }
        if (!pressed[i]) continue;
        for (int n=0;n<lane && o.step[k]!=k;++n) {
            k=o.step[k];
            if (claim[k]<0 || senior(g,claim[k])) claim[k]=g;
        }
    }
}

bool Fleet::push(int i,int alternate) {
    auto& a=cars[i];
    const int g=a.group;
    const auto& o=orders[g];
    const int start=seats[i];
    if (alternate<0 && (o.distance[start]==inf || o.step[start]==start)) return false;
    const int next=alternate<0?o.step[start]:alternate,j=owner[next];
    if (j<0 || cars[j].moving()) return false;
    // If the front cannot move, pass a nearby vacancy back through the
    // friendly column. Keep normal precedence for opposing columns. A
    // stationary shooter, worker or unit under a hold order is not a vacancy.
    auto canYield=[&](int c) {
        return relief(i) && (alternate>=0 || cars[c].wait>=patience) && !cars[c].moving() &&
               live[c].team==live[i].team && live[c].goal>=0 && !live[c].visitor &&
               (!live[c].reach || (alternate>=0 && cars[i].wait>=trapped && live[c].seekingOre)) &&
               c!=yielding;
    };
    auto displace=[&](int c) {
        // A lateral escape may only borrow space from willing friendlies.
        if (alternate>=0) return canYield(c) || (live[c].soft && live[c].team==live[i].team && !cars[c].moving());
        return pushable(c,g) || canYield(c);
    };
    if (cars[j].group==g && !canYield(j)) {
        // Followers inherit the claim, so the column goes through together.
        pressed[i]=std::max(pressed[i],pressed[j]-1);
        return false;
    }
    if (!displace(j)) return false;
    pressed[i]=hold;
    static constexpr int reach=600;
    std::vector<int> from(w*h,-1),open{next};
    from[next]=next; from[start]=start;
    int hole=-1,backup=-1;
    for (std::size_t n=0;n<open.size() && n<reach && hole<0;++n)
        adjacent(field,open[n],[&](int v) {
            if (hole>=0 || from[v]>=0) return;
            const int c=owner[v];
            if (c<0) {
                if (taken[v]) return;
                from[v]=open[n];
                if (!doors[v] && (claim[v]<0 || !senior(claim[v],cars[j].group))) hole=v;
                else if (backup<0) backup=v;
            } else if (displace(c)) { from[v]=open[n]; open.push_back(v); }
        });
    // Back along the lane only where there is no lay-by to turn into.
    if (hole<0) hole=backup;
    if (hole<0) return false;
    bool moved=false;
    for (int v=hole;v!=next;v=from[v]) {
        const int kept=claim[v];
        claim[v]=-1;
        if (!reserve(owner[from[v]],v)) { claim[v]=kept; break; }
        claim[v]=kept;
        pressed[owner[from[v]]]=0;
        ++yields; moved=true;
    }
    return reserve(i,next) || moved;
}

// If the through lane is still busy after giving way, let a stuck driver
// leave the mouth through a free neighbour, even when the shortest route
// initially goes the other way. Prefer room to turn and rejoin the column.
bool Fleet::sidestep(int i) {
    const int here=seats[i];
    const auto& o=orders[cars[i].group];
    const bool blocked=queues==Queues::flow && cars[i].wait>=trapped;
    if (live[i].visitor || (live[i].reach && !blocked) || o.bay[here]) return false;
    bool traffic=false;
    std::vector<std::tuple<int,int,int>> options;
    adjacent(field,here,[&](int v) {
        const int j=owner[v];
        if (taken[v] || (j>=0 && (blocked || cars[j].moving()))) traffic=true;
        if (taken[v] || doors[v] || (!blocked && claim[v]>=0)) return;
        if (j>=0) {
            if (blocked && !cars[j].moving() && live[j].team==live[i].team)
                options.emplace_back(1,o.distance[v],v);
            return;
        }
        int room=0;
        adjacent(field,v,[&](int k) {
            if (k!=here && !taken[k] && owner[k]<0) ++room;
        });
        if (room || blocked) options.emplace_back(-room,o.distance[v],v);
    });
    if (!traffic) return false;
    std::sort(options.begin(),options.end());
    for (const auto& [cost,distance,v]:options) {
        if (cost>0) {
            if (push(i,v)) return true;
        } else if (reserve(i,v)) {
            ++yields;
            return true;
        }
    }
    return false;
}

void Fleet::plan() {
    std::fill(taken.begin(),taken.end(),static_cast<unsigned char>(0));
    for (const auto& a:cars) if (a.moving()) taken[id(a.end)]=1;
    for (int g=0;g<int(orders.size());++g) if (orders[g].goal>=0 && waiting(g)) wave(orders[g]);
    priority.clear();
    // Cut off, or told nothing, a driver off its centre still goes to it.
    auto stranded=[&](int i) {
        const auto& o=orders[cars[i].group];
        return o.goal<0 || o.distance[seats[i]]==inf;
    };
    for (int i=0;i<int(cars.size());++i) {
        const auto& a=cars[i];
        const bool centred=a.start==pos(seats[i]);
        if (a.moving()?!due(i):centred && (stranded(i) || settled(i))) continue;
        if (!a.moving() || orders[a.group].goal<0 || !stranded(i)) priority.push_back(i);
    }
    const auto key=[&](int i) {
        const auto& a=cars[i];
        const int rank=relief(i)?-a.wait:(pressed[i]>0?lead[a.group]:inf);
        return std::tuple{rank,orders[a.group].goal<0?0:orders[a.group].distance[seats[i]],-a.wait,i};
    };
    std::sort(priority.begin(),priority.end(),[&](int a,int b){return key(a)<key(b);});
    claimLanes();
    bool any=false;
    const bool pulling=yielding>=0 && cars[yielding].moving();
    const bool escaping=!pulling && !escape.empty();
    // A continued pullout must not cost a free driver elsewhere a tick at
    // the boundary between two reservations.
    if (escaping) any=passing();
    if (firstInLine>=0 && firstInLine!=yielding) {
        const int i=firstInLine;
        const int kept=claim[gate];
        claim[gate]=-1;
        if (reserve(i,gate) || push(i)) any=true;
        claim[gate]=kept;
        if (cars[i].moving()) gate=-1; // the actual reservation now protects the route
    }
    // Do not wait for the whole map to stall before freeing the front row.
    // Slide disjoint chains in parallel. A shared interior car or claimed
    // vacancy belongs to the first chain.
    for (int i:priority) {
        if (i==yielding || cars[i].moving()) continue;
        const int g=cars[i].group;
        const auto& o=orders[g];
        if (o.goal<0 || settled(i)) continue;
        const int next=o.step[seats[i]];
        if (o.bay[next] && owner[next]>=0 && cars[owner[next]].group==g)
            any=shift(g,i) || any;
    }
    for (int i:priority) if (i!=yielding || cars[i].moving()) {
        if (cars[i].moving()?!fresh[i] && renew(i):
            stranded(i) || settled(i)?reserve(i,seats[i]):cruise(i,true)) any=true;
    }
    for (int i:priority)
        if (!cars[i].moving() && i!=yielding && (pressed[i]>0 || cars[i].wait>=patience) && push(i)) any=true;
    for (int i:priority) if (!cars[i].moving() && i!=yielding && relief(i) && cars[i].wait>=starved+hold &&
        !stranded(i) && sidestep(i)) any=true;
    // A stationary firing line can disconnect the remaining field. Such
    // drivers are absent from priority, even while a local retreat is safe.
    // Preserve the order and take a legal pullout until a path reopens.
    if (queues==Queues::flow) for (int i=0;i<int(cars.size());++i)
        if (live[i].goal>=0 && !cars[i].moving() && i!=yielding && cars[i].wait>=trapped &&
            stranded(i) && !orders[cars[i].group].singleFile && sidestep(i)) any=true;
    if (!pulling && !escaping && yielding>=0 && any) {
        // Once the oncoming column has cleared the recess a remote convoy
        // should not force the yielding driver to wait.
        bool near=false;
        for (int j:priority) if (j!=yielding && cars[j].group!=cars[yielding].group &&
            separation(cars[j].start,cars[yielding].start)<=square(3*32)) near=true;
        if (!near) { cruise(yielding,true); yielding=-1; }
    }
    if (!any && !pulling && yielding>=0) {
        any=cruise(yielding,true);
        yielding=-1;
    }
    for (int g=0;g<int(orders.size()) && !any;++g) if (strength[g]>1) any=shift(g);
    if (!any && !pulling) passing();
    // A convoy moving elsewhere must not suppress the normal paid-for
    // pullout between two trucks stuck beside a depot or factory.
    else if (any && yielding<0 && std::any_of(priority.begin(),priority.end(),[&](int i) {
        return cars[i].kind==Kind::miner && !cars[i].moving() && cars[i].wait>=100;
    })) passing(true);
}
}
