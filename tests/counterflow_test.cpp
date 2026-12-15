#include "wi/road_trial.hpp"
#include "wi/flow_pose.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <stdexcept>

namespace {
using namespace wi;
using namespace wi::p3;
using Motion=traffic::Tick;

void check(bool ok,const char* why) {
    if (!ok) throw std::logic_error(why);
}

enum class Run { single, reference, rolling, rapid };

// Captured on the T03.21 run and checked against the same scheduled
// closures and roster on the second pass.
struct Baseline {
    unsigned longest=0,p95=0;
    std::array<p3::Direction,2> side{};
};

struct Works {
    unsigned mask=0,after=180,until=540;
    const std::vector<int>* baseline=nullptr;
    std::vector<int>* record=nullptr;
    bool inFlight=false;
    Run run=Run::single;
    Baseline* previous=nullptr;
};

std::uint64_t play(const Grid& map,const std::string& name,Options opts,bool hold=false,Works job={}) {
    std::cout<<"P3 start "<<name<<std::endl;
    Crossing c(map,opts);
    const bool series=job.run!=Run::single;
    RoadPlan plan(job.run==Run::rolling?RoadPlan::Mode::scheduled:RoadPlan::Mode::off);
    unsigned reopened[4]{},restarted[4]{},stamp[4]{},peakRestart[4]{};
    unsigned lastOut[2]{},gap[2]{},firstOut[2]{},changes=0;
    unsigned reclosed=0,activePeak=0;
    flow::Poses poses;
    poses.reset(c.members());
    const auto& s=c.stats();
    std::ofstream csv("p3-"+name+".csv");
    csv<<"tick,open,owner,draining,inside,turns,east_in,east_out,east_arrived,east_wait,east_head,"
          "west_in,west_out,west_arrived,west_wait,west_head,digest";
    if (opts.split) csv<<",blocks,road1,road2,road3,road4,changed,first_after_clear";
    if (series) csv<<",phase,east_gap,west_gap,east_stop,west_stop,east_ticks_waiting,west_ticks_waiting,"
                       "restart1,restart2,restart3,restart4,diverted_while_blocked";
    csv<<'\n';
    std::vector<int> path(count,-1);
    unsigned roads[4]{},first[4]{},changed=0,firstNew=0,during=0,detours=0,settled=0;
    unsigned long long distance=0;
    std::vector<Motion> before;
    std::vector<int> cells(map.width()*map.height()),link(count);
    std::vector<bool> entered(count),left(count);
    std::vector<traffic::Pose> prior;
    for (auto& u:c.members()) {
        before.push_back(u.motion);
        prior.push_back(poses.sample(prior.size(),1,true));
    }
    std::uint64_t hash=14695981039346656037ULL;
    auto id=[&](Cell p){return p.y*map.width()+p.x;};
    unsigned closedAt=0,stalled=0,inside=0,admitted[2]{},passed[2]{},done[2]{};
    int lane=-1;
    unsigned used=0,turns=0,head[2]{},peak[2]{},worst[2]{};
    std::vector<unsigned> stationary(count),maxStops(count),totals(count),ended(count);
    std::vector<Cell> location(count);
    unsigned long long waited[2]{};
    const bool detailed=name=="balanced" || hold || opts.split;
    for (unsigned t=1;t<=26000 && !c.complete();++t) {
        if (hold && !closedAt && s.inside>=4) closedAt=t;
        const bool open=!closedAt || t>=closedAt+240;
        if (hold && closedAt && t==closedAt+120) {
            check(!s.inside,"Closure trapped traffic");
            c.batch(8);
        }
        if (job.inFlight && !job.mask && s.roads[0].entered) {
            job.mask=1;
            job.after=t-1;
            job.until=job.after+200;
        }
        const unsigned priorBlocks=s.blocks;
        unsigned desired=t>job.after && t<=job.until?job.mask:0u;
        if (job.run==Run::rolling) {
            plan.apply(c);
            for (auto event:works) if (event.after<t) desired=event.mask;
        } else {
            if (job.run==Run::rapid && t>90 && t<=810) {
                constexpr unsigned cycle[]{1,2,4,8,3,12,15,0};
                desired=cycle[((t-91)/5)%8];
            }
            if (desired!=priorBlocks) c.block(desired);
        }
        check(s.blocks==desired,"Incorrect barrier state");
        const bool blocked=desired!=0;
        if (desired!=priorBlocks) {
            ++changes;
            for (unsigned n=0;n<4;++n) {
                const unsigned bit=1u<<n;
                if (!((desired^priorBlocks)&bit)) continue;
                if ((desired&bit) && stamp[n] && !first[n]) ++reclosed;
                first[n]=stamp[n]=0;
                if (!(desired&bit)) {
                    stamp[n]=t-1;
                    ++reopened[n];
                }
            }
        }
        if (job.inFlight && t==job.after+1 && blocked)
            check(s.roads[0].clearing,"Lost committed crossing");
        const int previous=s.owner;
        const auto occupied=s.inside;
        bool request[2]{};
        for (unsigned i=0;i<count;++i) {
            const unsigned d=i<opts.east?0:1;
            const auto& b=before[i];
            if (!entered[i] && (!d || t>opts.delay) && b.part==b.duration && b.to==entry(d))
                request[d]=true;
        }
        c.tick(open);
        if (previous!=s.owner) {
            check(open && !occupied && s.owner>=0 && request[s.owner],"Invalid ownership");
            if (previous>=0) ++turns;
            used=0;
        }
        unsigned waiting[2]{};
        bool clearing[4]{};
        bool stopped[2]{};
        if (detailed) poses.capture(c.members());
        check(s.ticks==t && (!occupied || previous==s.owner),"Turn with occupants");
        std::fill(cells.begin(),cells.end(),-1);
        bool moving=false;
        for (unsigned i=0;i<count;++i) {
            const auto& u=c.members()[i];
            const auto m=u.motion,b=before[i];
            const unsigned d=i<opts.east?0:1;
            check(traffic::legal(map,m.from,m.to,false),"Wall or long move");
            moving|=m.from!=m.to;
            if (b.part<b.duration)
                check(m.from==b.from && m.to==b.to && m.part==b.part+1 &&
                      m.duration==b.duration,"Interrupted edge");
            else check(m.from==b.to && m.part==1,"Teleport");
            if (d && t<=opts.delay) check(m.from==m.to,"Early release");
            if (opts.split && !entered[i] && m.to.y!=row) {
                const auto root=entry(d);
                const int x=sign[d]*(root.x-m.to.x),y=sign[d]*(root.y-m.to.y);
                check(x>=0 && y>=0 && !(x && y && x<=reach && y<=reach),"Entered island");
                if (m.from!=m.to && m.part<m.duration && std::max(x,y)==reach)
                    clearing[2*d+(x==0)]=true;
                if (m.from!=m.to && m.part==1) {
                    distance+=m.duration;
                    if (std::max(x,y)==reach && path[i]<0) {
                        const unsigned n=2*d+(x==0);
                        check((!x || !y) && m.to==inlet(n) &&
                              m.from==bank(d,x?reach+1:0,y?reach+1:0),"Skipped an inlet");
                        check(!(s.blocks&(1u<<n)),"Entered blocked road");
                        path[i]=int(n);
                        ++roads[n];
                        if (job.baseline && path[i]!=(*job.baseline)[i]) {
                            ++changed;
                            if (desired&(1u<<(*job.baseline)[i])) ++detours;
                        }
                        if (desired&(3u<<(2*d))) ++during;
                        if (stamp[n] && !first[n]) {
                            first[n]=t-stamp[n];
                            ++restarted[n];
                            activePeak=std::max(activePeak,t-std::max(stamp[n],d?opts.delay:0u));
                            peakRestart[n]=std::max(peakRestart[n],first[n]);
                            if (!firstNew) firstNew=first[n];
                        }
                    } else if (path[i]>=0) check(std::max(x,y)<reach,"Road visited twice");
                    else check(std::max(x,y)>reach,"Bypassed checkpoint");
                }
            }
            if (m.from.y!=row && m.to.y==row && m.part==1) {
                check(!opts.split || path[i]>=0,"Missing inlet");
                check(open && !entered[i] && m.from==entry(d) &&
                      s.owner==int(d) && (!inside || lane==int(d)),"Opposing or closed entry");
                check(!request[1-d] || used<c.options().batch,"Exceeded contested batch");
                ++used;
                lane=int(d); ++inside; ++admitted[d]; entered[i]=true;
            }
            if (m.from.y==row && m.to.y==row && m.from!=m.to)
                check(m.to.x-m.from.x==sign[d],"Reversed in pass");
            if (m.from.y==row && m.to.y!=row && m.part==m.duration) {
                check(entered[i] && !left[i] && m.to==exitCell(d) && inside,"Bad pass");
                --inside; ++passed[d]; left[i]=true;
                if (!lastOut[d]) firstOut[d]=t;
                else gap[d]=std::max(gap[d],t-lastOut[d]);
                lastOut[d]=t;
            }
            check(entered[i]==u.assigned && left[i]==u.passed,"Pass accounting");
            if (u.arrived) check(left[i] && m.to==u.goal && u.exit.empty(),"Wrong bay");
            if (m.from==m.to && !u.arrived && (!d || t>opts.delay)) {
                ++waiting[d]; ++waited[d];
                worst[d]=std::max(worst[d],++stationary[i]);
                ++totals[i];
                if (stationary[i]>maxStops[i]) {
                    maxStops[i]=stationary[i];
                    location[i]=m.to;
                    ended[i]=t;
                }
                if (m.to==entry(d)) stopped[d]=true;
            } else stationary[i]=0;
            if (detailed) {
                auto view=poses.sample(i,0,true);
                const auto& old=prior[i];
                check(std::abs(view.center.x-old.center.x)<1e-9 &&
                      std::abs(view.center.y-old.center.y)<1e-9 &&
                      std::abs(std::remainder(view.degrees-old.degrees,360.))<1e-9,"Pose jump");
                prior[i]=poses.sample(i,1,true);
            }
            // Independent broad phase. Check all nearby pairs for the
            // exact minimum distance over the entire tick, including bends.
            for (int y=std::max(0,m.from.y-2);y<=std::min(map.height()-1,m.from.y+2);++y)
                for (int x=std::max(0,m.from.x-2);x<=std::min(map.width()-1,m.from.x+2);++x)
                    for (int j=cells[id({x,y})];j>=0;j=link[j])
                        check(traffic::separated(m,c.members()[j].motion),"Swept collision");
            link[i]=cells[id(m.from)]; cells[id(m.from)]=int(i);
            before[i]=m;
            hash^=(std::uint64_t(id(m.to))<<8)|(m.part<<4)|m.duration;
            hash*=1099511628211ULL;
        }
        check(turns==s.turns && used==s.batchUsed,"Wrong batch or turn count");
        check(inside==s.inside && (inside==0 || lane==s.owner),"Inside counter");
        if (blocked && !moving) ++settled;
        if (open && !moving && !blocked && t>opts.delay) ++stalled; else stalled=0;
        check(stalled<16,"Open pass stalled");
        csv<<t<<','<<open<<','<<s.owner<<','<<s.draining<<','<<s.inside<<','<<s.turns;
        for (unsigned d:{0u,1u}) {
            const auto& v=s.side[d];
            check(v.admitted==admitted[d] && v.passed==passed[d] && v.arrived>=done[d] &&
                  v.arrived<=v.passed,"Direction totals");
            check(gap[d]==v.maxGap && firstOut[d]==v.firstPass && lastOut[d]==v.lastPass,
                  "Pass time or interval mismatch");
            done[d]=v.arrived;
            head[d]=stopped[d]?head[d]+1:0;
            peak[d]=std::max(peak[d],head[d]);
            check(waiting[d]==v.waiting && waited[d]==v.waitTicks && worst[d]==v.longest &&
                  head[d]==v.gateWait && peak[d]==v.gatePeak,"Wrong wait accounting");
            csv<<','<<v.admitted<<','<<v.passed<<','<<v.arrived<<','<<v.waiting<<','<<v.gateWait;
        }
        csv<<','<<hash;
        if (opts.split) {
            csv<<','<<s.blocks;
            for (unsigned n=0;n<4;++n) {
                check(s.roads[n].clearing==(clearing[n] && (s.blocks&(1u<<n))),
                      "Barrier dropped on moving unit");
                const auto& road=s.roads[n];
                const bool pending=stamp[n] && !first[n];
                check(road.entered==roads[n] && road.resumed==first[n] && road.pending==pending &&
                      road.reopened==reopened[n] && road.restarted==restarted[n] &&
                      road.peakRestart==peakRestart[n],"Road tally");
                csv<<','<<roads[n];
            }
            csv<<','<<changed<<','<<firstNew;
            if (series) {
                csv<<','<<changes<<','<<gap[0]<<','<<gap[1]<<','<<worst[0]<<','<<worst[1]
                   <<','<<waited[0]<<','<<waited[1];
                for (auto duration:first) csv<<','<<duration;
                csv<<','<<detours;
            }
        }
        csv<<'\n';
    }
    csv.close(); check(bool(csv),"P3 CSV");
    check(c.complete() && !inside && s.held==(hold?240u:0u),"P3 did not settle");
    std::fill(cells.begin(),cells.end(),-1);
    for (auto& u:c.members()) {
        check(u.arrived && u.passed && cells[id(u.motion.to)]<0,"Duplicate parking");
        cells[id(u.motion.to)]=1;
    }
    for (unsigned i=0;i<count;++i) {
        const auto& stop=c.stop(i);
        check(stop.longest==maxStops[i] && stop.total==totals[i] && stop.end==ended[i] &&
              location[i]==stop.cell,"Individual wait mismatch");
    }
    if (series) {
        std::ofstream stops("p3-"+name+"-stops.csv");
        stops<<"unit,direction,longest_ticks,start_tick,end_tick,x,y,total_wait_ticks\n";
        for (unsigned i=0;i<count;++i) {
            const auto& w=c.stop(i);
            stops<<i+1<<','<<(c.side(i)?"west":"east")<<','<<w.longest<<','<<w.start()
                 <<','<<w.end<<',';
            if (w.longest) stops<<w.cell.x<<','<<w.cell.y;
            else stops<<',';
            stops<<','<<w.total<<'\n';
        }
        stops.close(); check(bool(stops),"Stop history CSV");
        std::sort(maxStops.begin(),maxStops.end());
        const auto tracked=probeUnit;
        const auto& probe=c.stop(tracked);
        std::cout<<"P3 stops_"<<name<<" p95="<<maxStops[474]<<" p99="<<maxStops[494]
                 <<" over60="<<std::count_if(maxStops.begin(),maxStops.end(),[](unsigned n){return n>750;})
                 <<" unit="<<tracked+1<<" peak="<<probe.longest<<" first="<<probe.start()
                 <<" last="<<probe.end<<" x="<<probe.cell.x<<" y="<<probe.cell.y
                 <<" total="<<probe.total<<std::endl;
    }
    const auto& a=s.side[0]; const auto& b=s.side[1];
    if (name=="old-f9") {
        const auto& stop=c.stop(probeUnit);
        check(stop.longest==1836 && stop.end==probeTick && stop.cell==Cell{45,23},
              "Original wait no longer reproducible");
    }
    if (name=="f9")
        check(std::max(a.longest,b.longest)<=750 && maxStops[474]<=700 &&
              a.finish<=3395 && b.finish<=2357 && b.maxGap<=147,"F9 delay regression");
    check(a.arrived==opts.east && b.arrived==count-opts.east,"Missing vehicles");
    if (name=="balanced") {
        check(s.ticks<=4000 && s.turns>0 && std::max(a.gatePeak,b.gatePeak)<=160 &&
              std::max(a.longest,b.longest)<=1250,"Default queue delay regression");
    }
    if (opts.split) {
        if (job.record) *job.record=path;
        if (job.record && !series) {
            for (auto n:roads) check(n>=80,"Unbalanced default road split");
            check(s.ticks<=4000 && std::max(a.longest,b.longest)<=1000,
                  "Default multi-road queue regression");
        }
        if (series) {
            unsigned requests=0,starts=0,maxRestart=0,unused=0;
            for (const auto& r:s.roads) {
                requests+=r.reopened;
                if (r.pending) ++unused;
                starts+=r.restarted;
                maxRestart=std::max(maxRestart,r.peakRestart);
            }
            check(requests==starts+reclosed+unused,"Lost reopening event");
            if (job.previous && job.run==Run::rolling) {
                check(requests==16 && starts==requests && s.ticks<=4000 &&
                      std::max(a.maxGap,b.maxGap)<=250,"Rolling trial recovery regression");
                auto& old=*job.previous;
                if (!opts.fair) old={maxStops.back(),maxStops[474],s.side};
                else {
                    check(maxStops.back()<old.longest && maxStops[474]<old.p95,
                          "Longest stop or P95 did not improve");
                    for (unsigned d=0;d<2;++d) {
                        check(s.side[d].maxGap<=old.side[d].maxGap,"Wider passage gap");
                        check(s.side[d].finish<=old.side[d].finish,"Slower directional finish");
                    }
                }
            }
            if (job.run==Run::rolling) check(!s.blocks && !plan.next() && changes==works.size() &&
                                            plan.applied()==changes,"Missed road change");
            if (job.run==Run::rapid) check(changes==144 && !s.blocks,"Rapid changes");
            check(a.firstPass && b.firstPass>opts.delay && a.finish && b.finish,"Starved direction");
            std::cout<<"P3 trial_"<<name<<" delay="<<opts.delay<<" steps="<<changes
                     <<" requests="<<requests<<" starts="<<starts<<" peakRestart="<<maxRestart
                     <<" activePeak="<<activePeak<<" reclosed="<<reclosed<<" unused="<<unused
                     <<" aGap="<<gap[0]<<" bGap="<<gap[1]<<" aTotal="<<waited[0]
                     <<" bTotal="<<waited[1]<<std::endl;
        }
        if (job.inFlight) check(job.mask && roads[0]>1,"No in-flight closure");
        if (job.mask==15) check(settled>0 && firstNew && firstNew<=8,"Failed full-stop restart");
        if (name=="block1") check(during && detours && first[0],"No diversion or return");
        check(roads[0]+roads[1]==opts.east && roads[2]+roads[3]==count-opts.east,"Inlet totals");
        std::cout<<"P3 roads_"<<name<<" a="<<roads[0]<<" b="<<roads[1]<<" c="<<roads[2]
                 <<" d="<<roads[3]<<" redirected="<<changed<<" detours="<<detours<<" during="<<during
                 <<" resumed="<<firstNew<<" r1="<<first[0]<<" r2="<<first[1]<<" r3="<<first[2]
                 <<" r4="<<first[3]<<" idle="<<settled<<" travel="<<distance<<std::endl;
    }
    std::cout<<"P3 result_"<<name<<" batch="<<c.options().batch<<" ticks="<<s.ticks<<" turns="<<s.turns
             <<" peak="<<s.peakInside<<" held="<<s.held<<" east="<<a.arrived<<" west="<<b.arrived
             <<" aFirst="<<a.firstPass<<" bFirst="<<b.firstPass<<" aDone="<<a.finish<<" bDone="<<b.finish
             <<" aHead="<<a.gatePeak<<" bHead="<<b.gatePeak<<" aWait="<<a.longest<<" bWait="<<b.longest
             <<" wait="<<a.waitTicks+b.waitTicks<<" hash="<<hash<<std::endl;
    return hash;
}
bool study(const Grid& map,Trial trial,unsigned rule) {
    auto opts=roster(trial); opts.survey=rule;
    Crossing c(map,opts);
    RoadPlan plan(RoadPlan::Mode::scheduled);
    const auto& s=c.stats();
    unsigned events=0,hops=0,shortStops=0,slow=0,motion=0;
    unsigned area[4]{},hopArea[4]{},duration[4]{};
    struct Measure { unsigned run=0,cycles=0,hops=0,gap=0; };
    std::array<Measure,count> track{};
    while (!c.complete() && s.ticks<4300) {
        plan.apply(c);
        c.tick();
        unsigned i=0;
        for (const auto& u:c.members()) {
            auto& x=track[i];
            const auto& m=u.motion;
            const auto d=c.side(i++);
            if (u.arrived || (d && s.ticks<=opts.delay)) continue;
            if (m.from!=m.to) {
                ++motion;
                if (m.part==1) {
                    ++x.run;
                    if (m.duration>(m.from.x!=m.to.x && m.from.y!=m.to.y?4:3)) ++slow;
                }
                continue;
            }
            if (!x.run) continue;
            const auto e=entry(d);
            const int k=u.passed?3:u.assigned?2:std::max(std::abs(m.to.x-e.x),std::abs(m.to.y-e.y))<=reach?1:0;
            ++area[k]; ++events;
            if (x.run==1 && x.cycles) { ++x.hops; ++hops; ++hopArea[k]; }
            ++x.cycles; x.run=0;
            x.gap=s.ticks;
        }
        i=0;
        for (const auto& u:c.members()) {
            auto& x=track[i++];
            if (x.gap && u.motion.from!=u.motion.to) {
                const unsigned ticks=s.ticks-x.gap;
                if (ticks<=2) ++shortStops;
                ++duration[ticks==1?0:ticks==2?1:ticks<=4?2:3];
                x.gap=0;
            }
        }
    }
    std::vector<unsigned> waits;
    const auto& a=s.side[0]; const auto& b=s.side[1];
    unsigned starts=0,peak=0,worst=0,who=0;
    for (unsigned i=0;i<count;++i) {
        waits.push_back(c.stop(i).longest);
        if (track[i].hops>worst) { worst=track[i].hops; who=i; }
    }
    std::sort(waits.begin(),waits.end());
    for (const auto& r:s.roads) { starts+=r.restarted; peak=std::max(peak,r.peakRestart); }
    std::cout<<"P3 study_"<<rule<<"f"<<8+unsigned(trial)<<" t="<<s.ticks
             <<" aEnd="<<a.finish<<" bEnd="<<b.finish<<" aGap="<<a.maxGap<<" bGap="<<b.maxGap
             <<" a="<<a.longest<<" b="<<b.longest<<" p95="<<waits[474]<<" starts="<<starts<<" peak="<<peak
             <<" total="<<a.waitTicks+b.waitTicks<<" events="<<events<<" hops="<<hops<<" short="<<shortStops
             <<" worst="<<worst<<" who="<<who+1<<" slow="<<slow<<" motion="<<motion;
    for (int j=0;j<4;++j) std::cout<<" area"<<j<<"="<<area[j]<<" hop"<<j<<"="<<hopArea[j]<<" len"<<j<<"="<<duration[j];
    std::cout<<std::endl;
    const unsigned n=unsigned(trial)-1;
    constexpr unsigned times[]={3395,3393,3592,3480},ae[]={3395,2357,3221,3480},be[]={2357,3393,3592,2907};
    constexpr unsigned ag[]={223,147,147,147},bg[]={147,218,218,223},worstWait[]={693,755,666,545},p95[]={662,680,545,497};
    return !rule || (s.ticks<=times[n] && a.finish<=ae[n] && b.finish<=be[n] && starts==16 &&
                    waits.back()<=worstWait[n] && waits[474]<=p95[n] && a.maxGap<=ag[n] && b.maxGap<=bg[n]);
}
}

int main(int argc,char** argv) try {
    if (argc!=2 && argc!=3) return 2;
    std::ifstream file(argv[1]);
    const Grid map(file);
    if (argc==3) {
        for (unsigned mode=0;mode<=480;++mode)
            if (study(map,Trial::west,mode) && study(map,Trial::east,mode) && study(map,Trial::combined,mode))
                study(map,Trial::late,mode);
        return 0;
    }
    const auto a=play(map,"balanced",{});
    check(a==play(map,"replay",{}),"Unstable crossing replay");
    play(map,"one",{250,1});
    play(map,"eight",{250,8});
    play(map,"wide",{250,32});
    play(map,"long",{250,64});
    play(map,"east",{350,16});
    play(map,"west",{150,16});
    play(map,"late",{250,16,360});
    play(map,"closure",{},true);
    play(map,"solo",{500,16});
    play(map,"soloWest",{0,16});
    Options split;
    split.split=true;
    std::vector<int> base;
    const auto clean=play(map,"split",split,false,{0,180,540,nullptr,&base});
    check(clean==play(map,"splitReplay",split),"Unstable multi-inlet replay");
    for (unsigned mask:{1u,2u,4u,8u,3u,5u,15u}) {
        Works job{mask,180,mask==15?660u:540u,&base};
        const auto result=play(map,"block"+std::to_string(mask),split,false,job);
        if (mask==1)
            check(result==play(map,"rerun",split,false,job),"Unstable diversion replay");
    }
    play(map,"mixed",split,true,{10,120,660,&base});
    play(map,"early",split,false,{1,0,840,&base});
    play(map,"committed",split,false,{0,0,0,&base,nullptr,true});

    std::array<Baseline,4> previous{};
    const auto compare=[&](const std::string& name,Options opts,bool fair,Baseline* old=nullptr) {
        opts.fair=fair;
        const std::string label=fair?name:"old-"+name;
        std::vector<int> paths;
        Works ref; ref.record=&paths; ref.run=Run::reference;
        play(map,label+"Open",opts,false,ref);
        Works work; work.baseline=&paths; work.run=Run::rolling; work.previous=old;
        const auto hash=play(map,label,opts,false,work);
        if (label=="f9")
            check(hash==play(map,"f9Replay",opts,false,work),"Unstable fair replay");
        if (name=="f12") {
            check(hash==play(map,label+"Replay",opts,false,work),"Unstable rolling replay");
            work.run=Run::rapid;
            play(map,fair?"rapid":"old-rapid",opts,false,work);
        }
    };
    for (bool fair:{false,true}) {
        compare("f9",roster(Trial::east),fair,&previous[0]);
        compare("f10",roster(Trial::west),fair,&previous[1]);
        compare("f11",roster(Trial::late),fair,&previous[2]);
        compare("f12",roster(Trial::combined),fair,&previous[3]);
        compare("thinWest",{450,16,360,0,true},fair);
        compare("thinEast",{50,16,0,0,true},fair);
        for (unsigned batch:{8u,32u,64u})
            compare("quota"+std::to_string(batch),{350,batch,360,0,true},fair);
        compare("threeTwo",{300,16,0,0,true},fair);
        compare("offset",{225,16,175,0,true},fair);
        compare("fourOne",{400,16,180,0,true},fair);
    }
} catch (const std::exception& e) {
    std::cerr<<"P3 failed: "<<e.what()<<std::endl;
    return 1;
}
