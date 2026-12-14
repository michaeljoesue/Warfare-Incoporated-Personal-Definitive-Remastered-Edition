#include "wi/p2.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

namespace wi::flow {extern int option, weight;}
namespace {
using namespace wi;
using Clock=std::chrono::steady_clock;
using Motion=traffic::Tick;

void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL P2 "<<reason<<'\n'; std::exit(1); }
}
struct Audit {
    std::vector<Motion> previous;
    std::vector<int> bucket;
    std::vector<unsigned> exits,done,wait;
    unsigned waitMax=0,passed=0,arrived=0;
    unsigned stops=0,longStops=0,waitingTicks=0;
    std::vector<unsigned> personalPeak=std::vector<unsigned>(p2::count);
    std::uint64_t fingerprint=14695981039346656037ULL;
    explicit Audit(const flow::Passage& group):bucket(group.grid().width()*group.grid().height()),
        exits(group.members().size()),done(exits.size()),wait(exits.size()) {
        for (auto& u:group.members()) {
            previous.push_back(u.motion);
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
            check(m.duration==(moving?3:1) && (m.from.x==m.to.x || m.from.y==m.to.y),"Edge timing");
            if (done[i]) check(!moving && m.to==prev.to,"Left a parking place");
            // Two one-cell edges with origins three cells apart on either
            // axis cannot collide. Use the engine's swept test on all others.
            for (int y=std::max(0,m.from.y-2);y<=std::min(g.height()-1,m.from.y+2);++y)
                for (int x=std::max(0,m.from.x-2);x<=std::min(g.width()-1,m.from.x+2);++x) {
                    const int j=bucket[id({x,y})];
                    if (j!=-1) check(traffic::separated(m,roster[j].motion),"Swept collision");
                }
            check(bucket[id(m.from)]==-1,"Duplicate origin");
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
    unsigned longest,steps;
};

Report run(const Grid& grid,unsigned budget,bool close,const std::string& tag,
           flow::Merge merge=flow::Merge::pressure) {
    auto group=p2::approach(grid,merge);
    Audit audit(group);
    const auto before=Clock::now();
    group.order(p2::entry,p2::rally);
    const auto command=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-before).count();
    const auto request=group.builds();
    check(group.serial()==2 && request==2,"Request serial");
    std::ofstream log("p2-"+tag+".csv");
    log<<"step,nodes,total_nodes,planning,held_steps,move_count,waiting,max_wait,passed,arrived,blocked,replans,tick_ns\n";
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
           <<','<<s.blocked<<','<<(group.builds()-request)<<','<<elapsed<<'\n';
    }
    log.close();
    check(bool(log),"Write trace");
    std::sort(samples.begin(),samples.end());
    const auto p=[&](unsigned percentile){return samples[(samples.size()*percentile+99)/100-1];};
    std::sort(audit.personalPeak.begin(),audit.personalPeak.end());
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
    Report result{audit.fingerprint,{},s.longest,s.ticks};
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
} // namespace

int main(int argc,char** argv) {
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
    for (const int mode:{0,2,3,4,6,8,12,13,14,16,18,22,24,28,31,34,38,42,44,48}) for (const int weight:{6,12,18,24}) {
        wi::flow::option=mode; wi::flow::weight=weight;
        auto group=wi::p2::approach(map);
        group.order(wi::p2::entry,wi::p2::rally);
        unsigned stops=0,longStops=0,t=0;
        while (!group.complete() && group.stats().ticks<wi::p2::timeout) {
            group.tick(wi::p2::sliced);
            for (const auto& u:group.members()) {
                stops+=u.wait==1; longStops+=u.wait==125; t+=u.wait!=0;
            }
        }
        const auto& s=group.stats();
        std::cout<<"P2 pack="<<mode<<" w="<<weight<<" ticks="<<s.ticks<<" peak="<<s.longest
                 <<" stops="<<stops<<" long="<<longStops<<" total="<<t<<" done="<<s.arrived<<'\n';
    }
    wi::flow::option=0; wi::flow::weight=12;
    const auto local=run(map,wi::p2::sliced,false,"local",wi::flow::Merge::oldest);
    const auto baseline=run(map,wi::p2::full,false,"full");
    const auto batch=run(map,wi::p2::sliced,false,"sliced");
    check(baseline.final==batch.final && batch.hash==baseline.hash,"Slicing changed movement");
    check(batch.steps<local.steps && batch.longest<local.longest,"Merge regression");
    const auto replay=run(map,wi::p2::sliced,false,"replay");
    check(batch.hash==replay.hash && batch.final==replay.final,"Replay diverged");
    for (unsigned budget:{1024u,2048u,4096u})
        check(run(map,budget,false,std::to_string(budget)).final==batch.final,"Budget changed destinations");
    run(map,wi::p2::sliced,true,"reopen");
}
