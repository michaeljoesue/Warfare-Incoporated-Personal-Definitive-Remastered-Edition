#include "wi/p2.hpp"
#include "wi/flow_pose.hpp"
#include <array>
#include <cmath>
#include <sstream>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

namespace {
using namespace wi;
using Clock=std::chrono::steady_clock;
using Motion=traffic::Tick;

void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL P2 "<<reason<<'\n'; std::exit(1); }
}
double squared(viewport::Point a,viewport::Point b) {
    return (a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y);
}
struct Audit {
    flow::Poses poses;
    std::vector<std::array<viewport::Point,5>> centers;
    std::vector<traffic::Pose> last;
    double minimum=100,offset=0;
    void startView(const flow::Passage& group) {
        poses.reset(group);
        centers.resize(group.members().size());
        for (std::size_t i=0;i<centers.size();++i) last.push_back(poses.sample(i,1,true));
    }
    void inspect(int i) {
        const auto a=poses.sample(i,0,true),b=poses.sample(i,1,true);
        check(squared(a.center,last[i].center)<1e-18 &&
              std::abs(std::remainder(a.degrees-last[i].degrees,360.))<1e-9,"Visual jump");
        check(std::abs(b.degrees-a.degrees)<=45.000001,"Visual snap");
        last[i]=b;
        for (int k=0;k<=4;++k) {
            auto& point=centers[i][k];
            point=poses.sample(i,k*.25,true).center;
            offset=std::max(offset,squared(point,poses.sample(i,k*.25,false).center));
        }
    }
    std::vector<Motion> previous;
    std::vector<int> bucket,links;
    std::vector<Cell> facing;
    unsigned diagonals=0,turns=0;
    std::vector<unsigned> exits,done,wait;
    unsigned waitMax=0,passed=0,arrived=0;
    unsigned stops=0,longStops=0,waitingTicks=0;
    std::vector<unsigned> personalPeak=std::vector<unsigned>(p2::count);
    std::uint64_t fingerprint=14695981039346656037ULL;
    explicit Audit(const flow::Passage& group):bucket(group.grid().width()*group.grid().height()),
        exits(group.members().size()),done(exits.size()),wait(exits.size()) {
        for (auto& u:group.members()) {
            previous.push_back(u.motion);
            links.push_back(-1);
            facing.push_back(u.heading);
            check(u.motion.from!=u.motion.to && u.motion.part==1,"Override was not in flight");
        }
    }
    void verify(const flow::Passage& group) {
        const Grid& g=group.grid();
        const auto roster=group.members();
        const auto& s=group.stats();
        const auto id=[&](Cell p){ return p.x+p.y*g.width(); };
        std::fill(bucket.begin(),bucket.end(),-1);
        unsigned waiting=0;
        if (!centers.empty()) poses.capture(group);
        for (int i=0;i<int(roster.size());++i) {
            auto& u=roster[i];
            const auto& m=u.motion;
            const Motion prev=previous[i];
            check(traffic::legal(g,m.from,m.to,false),"Illegal move");
            if (prev.part<prev.duration) {
                check(m.from==prev.from && m.to==prev.to && m.duration==prev.duration &&
                      m.part==prev.part+1,"Interrupted edge");
            } else check(m.from==prev.to && m.part==1,"Teleport");
            const bool moving=m.from!=m.to;
            const bool diag=m.from.x!=m.to.x && m.from.y!=m.to.y;
            check(m.duration==(moving?(diag?4:3):1) &&
                  (!diag || group.routes()==flow::Routes::octile),"Edge timing");
            if (moving && m.part==1) {
                diagonals+=diag;
                turns+=u.heading!=facing[i];
                facing[i]=u.heading;
            }
            if (done[i]) check(!moving && m.to==prev.to,"Left a parking place");
            if (!centers.empty()) inspect(i);
            // Two one-cell edges with origins three cells apart on either
            // axis cannot collide. Use the engine's swept test on all others.
            for (int y=std::max(0,m.from.y-2);y<=std::min(g.height()-1,m.from.y+2);++y)
                for (int x=std::max(0,m.from.x-2);x<=std::min(g.width()-1,m.from.x+2);++x) {
                    for (int j=bucket[id({x,y})];j!=-1;j=links[j]) {
                        check(traffic::separated(m,roster[j].motion),"Swept collision");
                        if (!centers.empty()) for (int k=0;k<=4;++k)
                            minimum=std::min(minimum,squared(centers[i][k],centers[j][k]));
                    }
                }
            links[i]=bucket[id(m.from)];
            bucket[id(m.from)]=i;
            if (moving && m.part==m.duration && m.from==p2::entry) {
                check(m.to.x>p2::entry.x && !exits[i],"Wrong direction or repeated pass");
                exits[i]=s.ticks; ++passed;
            }
            if (u.arrived && !done[i]) {
                check(exits[i] && m.to.x>p2::entry.x && m.part==m.duration,"False finish");
                done[i]=s.ticks; ++arrived;
            }
            if (!moving && !u.arrived) { ++wait[i]; ++waiting; }
            else wait[i]=0;
            waitMax=std::max(waitMax,wait[i]);
            personalPeak[i]=std::max(personalPeak[i],wait[i]);
            if (wait[i]==1) ++stops;
            if (wait[i]==125) ++longStops; // One event per continuous wait of at least 10 game seconds.
            if (wait[i]) ++waitingTicks;
            check(wait[i]==u.wait && bool(exits[i])==u.passed,"Personal counters");
            previous[i]=m;
            fingerprint^=(std::uint64_t(id(m.to))<<4)|std::uint64_t(m.part);
            fingerprint*=1099511628211ULL;
        }
        check(s.passed==passed && s.arrived==arrived && s.waiting==waiting &&
              s.longest==waitMax,"Group counters");
    }
};

struct Report {
    std::uint64_t hash;
    std::vector<Cell> final;
    unsigned longest,steps,stops,longStops;
};

Report run(const Grid& grid,unsigned budget,bool close,const std::string& tag,
           flow::Merge merge=flow::Merge::pairs,flow::Routes routes=flow::Routes::axial) {
    auto group=p2::approach(grid,merge);
    Audit audit(group);
    if (tag=="oct") audit.startView(group);
    const auto before=Clock::now();
    group.order(p2::entry,p2::rally,routes);
    const auto command=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-before).count();
    const auto request=group.builds();
    check(group.serial()==2 && request==2,"Request serial");
    std::ofstream log("p2-"+tag+".csv");
    log<<"step,nodes,total_nodes,planning,held_steps,move_count,waiting,max_wait,passed,arrived,blocked,replans,tick_ns,stops,long_stops,diagonals,turns\n";
    std::vector<long long> samples;
    const auto& s=group.stats();
    unsigned first=0;
    long long planPeak=0;
    while (!group.complete() && s.ticks<p2::timeout) {
        const bool shut=close && s.ticks<240;
        const auto start=Clock::now();
        group.tick(budget,!shut);
        const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        samples.push_back(elapsed);
        if (s.nodes) planPeak=std::max<long long>(planPeak,elapsed);
        check(s.nodes<=budget && (!shut || !s.passed),"Budget or closed gate");
        if (s.passed && !first) first=s.ticks;
        audit.verify(group);
        log<<s.ticks<<','<<s.nodes<<','<<s.expanded<<','<<group.planning()<<','<<s.held
           <<','<<s.moving<<','<<s.waiting<<','<<s.longest<<','<<s.passed<<','<<s.arrived
           <<','<<s.blocked<<','<<(group.builds()-request)<<','<<elapsed
           <<','<<audit.stops<<','<<audit.longStops<<','<<audit.diagonals<<','<<audit.turns<<'\n';
    }
    log.close();
    if (!audit.centers.empty()) {
        audit.poses.capture(group,true);
        for (std::size_t i=0;i<group.members().size();++i) {
            const auto p=group.members()[i].motion.to;
            check(squared(audit.poses.sample(i,1,true).center,{p.x+.5,p.y+.5})<1e-18,"Parking drift");
        }
        std::cout<<"P2 display samples="<<s.ticks*5*p2::count<<" min_dist="<<std::sqrt(audit.minimum)
                 <<" max_offset="<<std::sqrt(audit.offset)<<'\n';
        check(audit.offset>.001 && audit.offset<.089*.089 && audit.minimum>.99*.99,"Visual clearance");
    }
    check(bool(log),"Write trace");
    std::sort(samples.begin(),samples.end());
    const auto p=[&](unsigned percentile){return samples[(samples.size()*percentile+99)/100-1];};
    std::sort(audit.personalPeak.begin(),audit.personalPeak.end());
    std::cout<<"P2 geo_"<<tag<<" diagonals="<<audit.diagonals<<" turns="<<audit.turns<<'\n';
    check((routes==flow::Routes::octile)==(audit.diagonals>0),"Unused directions");
    std::cout<<"P2 wait_"<<tag<<" stops="<<audit.stops<<" over10s="<<audit.longStops
             <<" dwell="<<audit.waitingTicks<<" median="<<audit.personalPeak[249]
             <<" p95="<<audit.personalPeak[474]<<'\n';
    std::cout<<"P2 "<<tag<<" budget="<<budget<<" steps="<<s.ticks<<" plan="<<s.planning
             <<" held="<<s.held<<" nodes="<<s.expanded<<" peak="<<s.peak
             <<" first="<<first<<" passed="<<s.passed<<" arrived="<<s.arrived
             <<" longest="<<s.longest<<" reroutes="<<(group.builds()-request)<<" blocks="<<s.blocked
             <<" order_ns="<<command<<" plan_max_ns="<<planPeak
             <<" p95_ns="<<p(95)<<" p99_ns="<<p(99)<<" max_ns="<<samples.back()
             <<" hash="<<audit.fingerprint<<'\n';
    check(s.passed==p2::count && s.arrived==p2::count && group.complete(),"Stranded units");
    check(s.longest && (!close || s.blocked>0),"Queue was not exercised");
    Report result{audit.fingerprint,{},s.longest,s.ticks,audit.stops,audit.longStops};
    for (const auto& u:group.members()) {
        const auto p=u.motion.to;
        check(std::find(result.final.begin(),result.final.end(),p)==result.final.end(),"Overlapping parking");
        result.final.push_back(p);
    }
    // Check the actual accepted cells against a separate uniform-cost
    // reference. No unoccupied passable cell may be closer to the flag.
    int farthest=0;
    for (auto p:result.final) farthest=std::max(farthest,std::abs(p.x-p2::rally.x)+std::abs(p.y-p2::rally.y));
    for (int y=0;y<grid.height();++y) for (int x=0;x<grid.width();++x)
        if (grid.passable({x,y}) && std::abs(x-p2::rally.x)+std::abs(y-p2::rally.y)<farthest)
            check(std::find(result.final.begin(),result.final.end(),Cell{x,y})!=result.final.end(),"Parking hole");
    return result;
}
void checkDirections() {
    std::istringstream source("S......\n.......\n.......\n.......\n.......\n.......\n.......\n");
    const Grid grid(source);
    const Cell start[]{ {3,3} };
    for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
        if (!x && !y) continue;
        flow::Passage group(grid,start);
        const Cell goal{3+2*x,3+2*y};
        group.order({3+x,3+y},goal,flow::Routes::octile);
        const unsigned total=(x && y)?8:6;
        for (unsigned n=0;n<total;++n) {
            group.tick(p2::full);
            check(group.members()[0].heading==Cell{x,y} &&
                  group.complete()==(n+1==total),"Compass or weighted arrival");
        }
    }
    std::istringstream blocked("S#..\n....\n....\n....\n");
    const Grid corner(blocked);
    const Cell origin[]{{0,0}};
    flow::Passage group(corner,origin);
    group.order({1,1},{2,2},flow::Routes::octile);
    group.tick(p2::full);
    check(group.members()[0].motion.to==Cell{0,1},"Diagonal cut a wall");
}
} // namespace

int main(int argc,char** argv) {
    checkDirections();
    if (argc!=2) return 2;
    std::ifstream source(argv[1]);
    const wi::Grid map(source);
    for (int y=0;y<map.height();++y)
        check(map.passable({wi::p2::entry.x,y})==(y==wi::p2::entry.y),"Bypass");
    // Replace an unfinished search without allowing a stale field or
    // retired budget to leak into the next command.
    {
        auto group=wi::p2::approach(map);
        group.order(wi::p2::entry,wi::p2::rally);
        group.tick(100);
        check(group.planning() && group.stats().expanded==100,"Partial field");
        group.order(wi::p2::entry,{101,59});
        check(group.stats().expanded==0 && group.serial()==3,"Revision reset");
        while (!group.complete() && group.stats().ticks<wi::p2::timeout) group.tick(wi::p2::sliced);
        check(group.complete(),"Replacement not completed");
        for (auto& u:group.members()) {
            const auto p=u.motion.to;
            check(std::abs(p.x-101)+std::abs(p.y-59)<=16,"Stale destination");
        }
    }
    const auto local=run(map,wi::p2::sliced,false,"local",wi::flow::Merge::oldest);
    const auto pressure=run(map,wi::p2::sliced,false,"load",wi::flow::Merge::pressure);
    const auto baseline=run(map,wi::p2::full,false,"full");
    const auto batch=run(map,wi::p2::sliced,false,"sliced");
    check(baseline.final==batch.final && batch.hash==baseline.hash,"Slicing changed movement");
    check(batch.stops<pressure.stops,"More stop-and-go than load-only");
    check(batch.steps<local.steps && batch.longest<local.longest,"Merge regression");
    const auto replay=run(map,wi::p2::sliced,false,"replay");
    check(batch.hash==replay.hash && batch.final==replay.final,"Replay diverged");
    for (unsigned budget:{1024u,2048u,4096u})
        check(run(map,budget,false,std::to_string(budget)).final==batch.final,"Budget changed destinations");
    run(map,wi::p2::sliced,true,"reopen");
    check(batch.hash==14739411713822592213ULL,"T03.8 four-way reference changed");
    using wi::flow::Merge;
    const auto eight=wi::flow::Routes::octile;
    const auto oct=run(map,wi::p2::sliced,false,"oct",Merge::pairs,eight);
    check(oct.hash==15713138725776832829ULL,"T03.9 eight-way reference changed");
    check(oct.steps<batch.steps && oct.longest<batch.longest && oct.stops<batch.stops &&
          oct.longStops<batch.longStops,"Eight-way queue regression");
    for (auto p:oct.final)
        check(std::find(batch.final.begin(),batch.final.end(),p)!=batch.final.end(),"Parking set changed");
    const auto full=run(map,wi::p2::full,false,"octfull",Merge::pairs,eight);
    const auto repeat=run(map,wi::p2::sliced,false,"octreplay",Merge::pairs,eight);
    check(oct.hash==full.hash && oct.hash==repeat.hash &&
          oct.final==full.final && oct.final==repeat.final,"Eight-way replay or slicing");
    run(map,wi::p2::sliced,true,"octgate",Merge::pairs,eight);
    run(map,wi::p2::sliced,false,"octload",Merge::pressure,eight);
    run(map,wi::p2::sliced,false,"octwait",Merge::oldest,eight);
}
