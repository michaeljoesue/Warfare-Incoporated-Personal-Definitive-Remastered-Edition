#include "wi/p2.hpp"
#include "wi/response.hpp"
#include "wi/flow_pose.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <sstream>

namespace {
using namespace wi;
using Motion=traffic::Tick;
using flow::Passage;

void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL P2 redirect "<<reason<<'\n'; std::exit(1); }
}

// Compare the final occupied cells to a separate flood from the last
// accepted flag. No stale reservation may survive, even behind a wall.
void verifyParking(const Passage& group) {
    const auto& grid=group.grid();
    const auto index=[&](Cell p){return p.y*grid.width()+p.x;};
    std::vector<unsigned char> target(grid.width()*grid.height(),0);
    std::vector<Cell> search{group.rally()};
    target[index(search[0])]=1;
    for (unsigned k=0;k<p2::count;++k) {
        const auto p=search.at(k);
        target[index(p)]=2;
        for (Cell d:{Cell{1,0},Cell{-1,0},Cell{0,-1},Cell{0,1}}) {
            const Cell q{p.x+d.x,p.y+d.y};
            if (q.x<=p2::entry.x || !grid.passable(q) || target[index(q)]) continue;
            search.push_back(q); target[index(q)]=1;
        }
    }
    for (const auto& u:group.members()) {
        auto& bay=target[index(u.motion.to)];
        check(u.arrived && u.passed && u.exit.empty() && bay==2,"Stale or duplicate parking");
        bay=0;
    }
}

struct Trial {
    Passage group;
    flow::Poses poses;
    std::vector<Motion> last;
    std::vector<traffic::Pose> rendered;
    std::vector<int> bucket,link;
    std::vector<bool> crossed,parked;
    std::ofstream trace;
    unsigned priorYield=0;
    std::vector<Cell> expected=std::vector<Cell>(p2::count,p2::rally);
    unsigned requests=0,released=0,passed=0,first=0,issued=0,oldPassed=0;
    unsigned oblique=0,late=0,priorPlan=0,advance=0,nodes=0;
    std::uint64_t hash=14695981039346656037ULL;

    Trial(const Grid& map,const std::string& name,flow::Handoff policy=flow::Handoff::carry,
          flow::Repeat repeat=flow::Repeat::adaptive):
        group(p2::approach(map,flow::Merge::pairs,policy,flow::Parking::nearby,repeat)),
        bucket(map.width()*map.height()),link(p2::count),
        crossed(p2::count),parked(p2::count),trace("p2-change-"+name+".csv") {
        group.order(p2::entry,p2::rally,flow::Routes::octile);
        poses.reset(group);
        for (auto& u:group.members()) {
            last.push_back(u.motion);
            rendered.push_back(poses.sample(rendered.size(),1,true));
        }
        trace<<"tick,serial,x,y,nodes,planning,moving,waiting,passed,arrived,open,hash\n";
    }

    void select(const std::vector<unsigned>& ids,Cell goal) {
        const auto before=group.stats();
        check(group.retarget(ids,goal),"Subgroup rejected");
        priorYield=0;
        ++requests;
        for (auto i:ids) expected[i]=goal;
        check(!group.retarget(ids,goal) && !group.retarget(ids,{1,64}) &&
              !group.retarget(std::vector<unsigned>{0,p2::count},p2::north) &&
              !group.retarget(std::span<const unsigned>{},p2::north),"Invalid subgroup accepted");
        check(group.serial()==2+requests && before.ticks==group.stats().ticks &&
              before.passed==group.stats().passed,"Subgroup counters");
        for (unsigned i=0;i<p2::count;++i) {
            const auto& u=group.members()[i];
            check(u.motion==last[i] && u.goal==expected[i],"Wrong subgroup or interrupted edge");
            parked[i]=u.arrived;
        }
    }

    void change(Cell goal) {
        priorYield=0;
        std::fill(expected.begin(),expected.end(),goal);
        const auto s=group.stats();
        priorPlan+=group.planning();
        issued=s.ticks; oldPassed=s.passed;
        released+=s.arrived;
        for (const auto& m:last) {
            oblique+=m.duration==4 && m.part<4;
            late+=m.from==p2::entry && m.from!=m.to && m.part<m.duration;
        }
        const auto builds=group.builds();
        check(group.retarget(goal),"Change refused");
        ++requests;
        check(group.rally()==goal && group.stats().ticks==s.ticks &&
              group.stats().passed==s.passed && !group.stats().arrived,"Counters on order");
        check(!group.retarget(goal) && !group.retarget({-1,1}) &&
              !group.retarget({127,127}) && !group.retarget({20,64}) &&
              !group.retarget(p2::entry) && group.serial()==2+requests &&
              group.rally()==goal && group.builds()==builds+1,"Invalid order changed state");
        for (unsigned i=0;i<p2::count;++i) {
            const auto& u=group.members()[i];
            check(u.motion==last[i] && u.exit.empty() && !u.arrived,"Old route or snapped edge");
            parked[i]=false;
        }
        first=nodes=0;
    }

    void tick(unsigned budget,bool admit=true) {
        const auto& s=group.stats();
        const auto& grid=group.grid();
        const auto index=[&](Cell p){return p.y*grid.width()+p.x;};
        group.tick(budget,admit);
        poses.capture(group);
        check(s.nodes<=budget && group.serial()==2+requests,"Budget or stale search");
        if (requests && !first) {
            nodes+=s.nodes;
            if (!group.planning()) first=s.ticks-issued;
        }
        std::fill(bucket.begin(),bucket.end(),-1);
        unsigned arrived=0,woken=0;
        const auto roster=group.members();
        for (unsigned i=0;i<p2::count;++i) {
            const auto& u=roster[i];
            const auto& m=u.motion;
            const auto prev=last[i];
            check(traffic::legal(grid,m.from,m.to,false),"Wall or illegal edge");
            if (prev.part<prev.duration) {
                check(m.from==prev.from && m.to==prev.to && m.duration==prev.duration &&
                      m.part==prev.part+1,"Cancelled committed edge");
            } else check(m.from==prev.to && m.part==1,"Teleport");
            check(u.goal==expected[i],"Another order overwritten");
            if (group.redirected() && !group.split()) check(u.exit.empty(),"Reused old route");
            if (group.redirected() && group.planning() && m.part==1 && m.from!=m.to) {
                check(m.from.x<p2::entry.x,"Moved on a stale exit field");
                ++advance;
            }
            if (m.part==1 && m.to==p2::entry && m.from!=m.to) check(admit,"Gate leak");
            if (crossed[i]) check(m.from.x>p2::entry.x && m.to.x>p2::entry.x,"Crossed back");
            if (m.from==p2::entry && m.to!=p2::entry && m.part==m.duration) {
                check(!crossed[i] && m.to.x>p2::entry.x,"Double passage");
                crossed[i]=true; ++passed;
            }
            if (parked[i]) {
                if (!u.arrived) ++woken;
                else check(m.to==prev.to && m.from==m.to,"Left final cell");
            }
            check(u.passed==crossed[i] && (!u.arrived || u.passed),"Pass counter");
            parked[i]=u.arrived; arrived+=u.arrived;
            const auto view=poses.sample(i,0,true);
            const auto& old=rendered[i];
            check(std::abs(view.center.x-old.center.x)<1e-9 &&
                  std::abs(view.center.y-old.center.y)<1e-9 &&
                  std::abs(std::remainder(view.degrees-old.degrees,360.))<1e-9,"Pose discontinuity");
            rendered[i]=poses.sample(i,1,true);
            for (int y=std::max(0,m.from.y-2);y<=std::min(grid.height()-1,m.from.y+2);++y)
                for (int x=std::max(0,m.from.x-2);x<=std::min(grid.width()-1,m.from.x+2);++x)
                    for (int j=bucket[index({x,y})];j>=0;j=link[j])
                        check(traffic::separated(m,roster[j].motion),"Swept collision");
            link[i]=bucket[index(m.from)];
            bucket[index(m.from)]=int(i);
            last[i]=m;
            hash^=(std::uint64_t(index(m.to))<<8)|(m.part<<4)|m.duration;
            hash*=1099511628211ULL;
        }
        check(priorYield+woken==group.yielding(),"Unaccounted parking departure");
        priorYield=group.yielding();
        check(s.passed==passed && s.arrived==arrived,"Incorrect totals");
        trace<<s.ticks<<','<<group.serial()<<','<<group.rally().x<<','<<group.rally().y
             <<','<<s.nodes<<','<<group.routing()<<','<<s.moving<<','<<s.waiting<<','
             <<s.passed<<','<<s.arrived<<','<<admit<<','<<hash<<'\n';
    }
};

void parkingStudy(const Grid& grid) {
    using namespace wi::p2;
    auto parked=approach(grid);
    parked.order(entry,rally,flow::Routes::octile);
    while (!parked.complete() && parked.stats().ticks<timeout) parked.tick(sliced);
    std::vector<unsigned> first,second;
    for (unsigned i=0;i<count;i+=2) {
        first.push_back(i);
        if (!(i%4)) second.push_back(i);
    }
    for (unsigned mode:{0u,2u,9u,11u,16u,18u,20u,21u,22u,23u,116u,118u,120u,121u,122u,123u,216u,218u,220u,221u,222u,223u,318u,320u,322u}) {
        unsigned lim=mode%100;
        unsigned weight=mode/100;
        if (!weight) weight=1;
        else weight=weight==1?2:weight==2?4:12;
        auto report=[&](flow::Passage g,Cell goal,const std::string& k,bool partial) {
            auto& ids=partial?second:first;
            const auto initial=g.stats();
            Response starts;
            starts.begin(g,ids,goal);
            if (!g.retarget(ids,goal)) throw std::logic_error("Study command");
            unsigned total=0,big=0;
            for (unsigned step=0;step<1600 && !g.complete();++step) {
                g.tick(sliced); starts.sample(g); total+=g.stats().waiting;
                for (const auto& u:g.members()) big=std::max(big,std::min(step+1,u.wait));
            }
            unsigned mx=0,target=0,others=0,bad=0;
            for (unsigned i=0;i<count;++i) {
                const auto& u=g.members()[i];
                const int x=u.motion.to.x-u.goal.x,y=u.motion.to.y-u.goal.y;
                const unsigned d=x*x+y*y;
                mx=std::max(mx,d);bad+=d>400;
                if (starts.delay[i]) target=std::max(target,d);
                else others=std::max(others,d);
            }
            const auto& z=g.stats();
            std::cout<<"P2 space_"<<k<<"-"<<mode<<" half="<<starts.half<<" last="<<starts.last
                     <<" maxR2="<<mx<<" own="<<target<<" other="<<others<<" far="<<bad
                     <<" longest="<<big<<" wait="<<total<<" kept="<<z.retained<<" done="<<z.ticks-initial.ticks
                     <<" nodes="<<z.expanded-initial.expanded<<" retry="<<g.failed<<" arrived="<<z.arrived<<std::endl;
        };
        auto g=parked;
        g.study=mode<12?mode:(lim<<16)|(weight<<8)|9;
        report(g,north,"north",false);
        report(g,south,"south",false);
        if (!g.retarget(first,north)) throw std::logic_error("setup");
        for (unsigned j=1;j<=90;++j) {
            g.tick(sliced);
            if (j==12) report(g,south,"early",true);
        }
        report(g,south,"quarter",true);
    }
}

// Replay a second order against a copy that received only the first.
// Count a delay as a trajectory change even if the eventual bay matches.
std::uint64_t repeatOrder(const Grid& grid,const std::string& name,unsigned gap,
                          unsigned stride=2,unsigned firstAt=1977,unsigned budget=p2::sliced,
                          flow::Repeat repeat=flow::Repeat::adaptive) {
    using namespace wi::p2;
    Trial t(grid,"repeat-"+name,flow::Handoff::carry,repeat);
    auto& run=t.group;
    const auto& s=run.stats();
    std::vector<unsigned> first,second;
    for (unsigned i=0;i<count;++i) {
        if (i%2==0) first.push_back(i);
        if (i%stride==0) second.push_back(i);
    }
    while (s.ticks<firstAt && !run.complete()) t.tick(sliced);
    t.select(first,north);
    for (unsigned j=0;j<gap;++j) t.tick(sliced);
    check(!run.complete(),"Missing active order");
    auto control=run;
    const auto initialNodes=s.expanded;
    Response starts;
    starts.begin(run,second,south);
    t.select(second,south);
    struct Record {
        unsigned wait=0,peak=0,streak=0;
        bool booked=false,early=false,changed=false,extraStop=false;
    };
    std::vector<Record> log(count);
    for (unsigned i=0;i<count;++i) {
        const auto& u=control.members()[i];
        log[i].booked=!starts.delay[i] && !u.arrived && u.bay>=0;
    }
    unsigned peak=0;
    for (unsigned j=1;j<=timeout && !(run.complete() && control.complete());++j) {
        if (!run.complete()) {
            t.tick(budget);
            starts.sample(run);
            peak=std::max(peak,s.nodes);
        }
        if (!control.complete()) control.tick(budget);
        const auto motion=[&](const Passage& g,unsigned i) {
            const auto& m=g.members()[i].motion;
            return g.stats().ticks<starts.issued+j?Motion{m.to,m.to,1,1}:m;
        };
        for (unsigned i=0;i<count;++i) {
            auto& r=log[i];
            const auto a=motion(run,i),b=motion(control,i);
            const bool waiting=a.from==a.to && !run.members()[i].arrived;
            r.streak=waiting?r.streak+1:0;
            r.peak=std::max(r.peak,r.streak);
            r.wait+=waiting;
            if (starts.delay[i]) continue;
            r.early|=j<=48 && a!=b;
            r.changed|=a!=b;
            r.extraStop|=waiting && b.from!=b.to;
        }
    }
    check(run.complete() && control.complete() && starts.started==second.size(),"Repeat stranded");
    std::ofstream out("p2-repeat-"+name+".csv");
    out<<"id,selected,start,wait,peak,booked,early,changed,extra_stop,radius_squared\n";
    unsigned early=0,changed=0,extraStop=0,booked=0,lost=0,longest=0,radius=0,wait=0;
    for (unsigned i=0;i<count;++i) {
        const auto& r=log[i];
        const auto& u=run.members()[i];
        const int dx=u.motion.to.x-u.goal.x,dy=u.motion.to.y-u.goal.y;
        const unsigned rr=unsigned(dx*dx+dy*dy);
        radius=std::max(radius,rr);
        longest=std::max(longest,r.peak);
        early+=r.early; changed+=r.changed; extraStop+=r.extraStop;
        booked+=r.booked; lost+=r.booked && r.changed; wait+=r.wait;
        out<<i<<','<<(starts.delay[i]!=0)<<','<<starts.delay[i]<<','<<r.wait<<','<<r.peak
           <<','<<r.booked<<','<<r.early<<','<<r.changed<<','<<r.extraStop<<','<<rr<<'\n';
    }
    const auto elapsed=s.ticks-starts.issued;
    check(radius<=25*25 && s.arrived==count && s.passed==count,"Bad repeat arrival");
    for (const auto& u:run.members())
        check(!u.diverting && u.exit.empty(),"Stale booking after repeat");
    if (run.builds()==control.builds())
        check(run.stats().retained==booked && !lost,"Retained itinerary changed");
    if (name=="quarter" || name=="slow" || name=="sixth")
        check(booked && !changed && !extraStop,"Another column was interrupted");
    if (name=="quarter")
        check(booked==141 && starts.last<585 && elapsed<799 && s.expanded-initialNodes<232917,
              "Partial repeat regression");
    if (name=="reverse")
        check(extraStop<24 && starts.last<489 && elapsed<666 && s.expanded-initialNodes<310888,
              "Mass turn regression");
    if (name=="overlap")
        check(extraStop<159 && starts.last<612 && elapsed<866 && s.expanded-initialNodes<382721,
              "Overlapping repeat regression");
    if (name=="mix")
        check(booked==118 && !lost && elapsed<1091 && s.expanded-initialNodes<310000,
              "Gate repeat regression");
    out.close(); check(bool(out),"Repeat summary");
    t.trace.close(); check(bool(t.trace),"Repeat trace");
    std::cout<<"P2 repeat_"<<name<<" n="<<second.size()<<" at="<<starts.issued
             <<" half="<<starts.half<<" last="<<starts.last<<" early="<<early
             <<" changed="<<changed<<" extra="<<extraStop<<" booked="<<booked<<" lost="<<lost
             <<" longest="<<longest<<" wait="<<wait<<" maxR2="<<radius
             <<" builds="<<run.builds()-control.builds()<<" done="<<s.ticks-starts.issued
             <<" nodes="<<s.expanded-initialNodes
             <<" peak="<<peak<<" hash="<<t.hash<<std::endl;
    return t.hash;
}

// Replace the same pending order twice. One tick cannot finish a
// long route at this budget. Neither old searches nor a second departure
// request may survive the last command.
void supersedeBatch(const Grid& grid) {
    using namespace wi::p2;
    Trial t(grid,"supersede-batch");
    auto& run=t.group;
    std::vector<unsigned> first,second;
    for (unsigned i=0;i<count;i+=2) {
        first.push_back(i);
        if (i%4==0) second.push_back(i);
    }
    while (!run.complete() && run.stats().ticks<timeout) t.tick(sliced);
    t.select(first,north);
    for (unsigned i=0;i<90;++i) t.tick(sliced);
    const auto builds=run.builds();
    t.select(second,south);
    t.tick(16);
    t.select(second,north);
    t.select(second,{112,46});
    check(run.builds()==builds,"Unexpected rebuild on repeated pending order");
    for (unsigned i=0;i<timeout && !run.complete();++i) t.tick(sliced);
    check(run.complete() && !run.routing(),"Pending order did not settle");
    for (const auto& u:run.members())
        check(!u.diverting && u.exit.empty(),"Stale diversion");
}

struct Command { unsigned step; Cell target; };
std::uint64_t run(const Grid& map,std::string name,std::initializer_list<Command> orders,
                  unsigned budget=p2::sliced,bool close=false) {
    Trial t(map,name);
    const auto& s=t.group.stats();
    for (const auto& cmd:orders) {
        while (!t.group.complete() && s.ticks<cmd.step) t.tick(budget,!close || s.ticks>=240);
        if (cmd.step==1977) check(t.group.complete(),"Expected settled column");
        t.change(cmd.target);
    }
    while (!t.group.complete() && s.ticks<t.issued+p2::timeout)
        t.tick(budget,!close || s.ticks>=240);
    t.trace.close();
    check(bool(t.trace),"Missing trace");
    std::cout<<"P2 change_"<<name<<" orders="<<t.requests<<" at="<<t.issued
             <<" already="<<t.oldPassed<<" released="<<t.released<<" diag="<<t.oblique
             <<" crossing="<<t.late<<" replaced="<<t.priorPlan<<" west="<<t.advance
             <<" ready="<<t.first<<" nodes="<<t.nodes<<" finish="<<s.ticks<<" passed="<<s.passed
             <<" arrived="<<s.arrived<<" peak="<<s.longest<<" hash="<<t.hash<<std::endl;
    check(s.passed==p2::count && t.group.complete(),"Stranded column");
    if (name=="search") check(t.priorPlan,"Missing partial search");
    if (name=="far" || name=="edge")
        check(s.longest<750,"Over one minute queued in boundary case");
    if (name=="live") check(t.oblique && t.released && t.oldPassed<p2::count,"Not a live override");
    if (name=="cross") check(t.late,"Missing in-flight gate crossing");
    if (name=="burst") check(t.priorPlan && t.advance,"Stale or frozen planner");
    if (close) check(s.blocked>0,"Gate not exercised");
    verifyParking(t.group);
    return t.hash;
}
std::uint64_t groups(const Grid& grid,const std::string& tag,unsigned at,
                     unsigned stride,unsigned budget=p2::sliced) {
    Trial t(grid,"group-"+tag);
    const auto& s=t.group.stats();
    std::vector<unsigned> first,second;
    for (unsigned i=0;i<p2::count;++i) {
        if (i%stride==0) first.push_back(i);
        else if (i%stride==1) second.push_back(i);
    }
    if (tag=="replace") {
        t.tick(budget); t.change(p2::south);
    }
    const auto approachBudget=tag=="parkedSliced"?p2::sliced:budget;
    while (!t.group.complete() && s.ticks<at) t.tick(approachBudget,tag!="hold" || s.ticks>=240);
    if (tag=="parkedSliced") check(t.group.complete(),"Low-budget departure needs a settled lot");
    const auto before=s.passed,done=s.arrived;
    if (tag=="firstWest") {
        first.clear();
        for (unsigned i=0;i<p2::count && first.size()<12;++i)
            if (t.last[i].to.x<50) first.push_back(i);
        check(first.size()==12,"Missing upstream sample");
    }
    if (tag=="boxed") {
        first.clear();
        for (unsigned i=0;i<p2::count;++i)
            if (t.last[i].to==p2::rally) first.push_back(i);
        check(first.size()==1,"Center missing");
    }
    std::cout<<"P2 start_"<<tag<<" at="<<s.ticks<<" selected="<<first.size()<<std::endl;
    Cell goal=p2::north;
    if (tag=="overlap") goal={105,64};
    if (tag=="mix1230") goal={112,46};
    if (tag=="south" || tag=="firstWest" || tag=="mix1050" || tag=="quarter") goal=p2::south;
    t.select(first,goal);
    if (tag=="burst" || tag=="cross" || tag=="join") {
        for (int i=0;i<(tag=="burst"?1:180);++i) t.tick(budget);
        t.select(second,p2::south);
    }
    if (tag=="cross" || tag=="burst") {
        for (int i=0;i<(tag=="burst"?1:600);++i) t.tick(budget);
        t.select(first,{104,90});
        t.select(second,{104,36});
    }
    if (tag=="join") {
        for (int i=0;i<90;++i) t.tick(budget);
        t.change(p2::south);
        check(!t.group.split(),"Whole order did not take over");
    }
    while (!t.group.complete() && s.ticks<at+p2::timeout) t.tick(budget,tag!="hold" || s.ticks>=240);
    unsigned radius2=0,selected=0;
    std::vector<unsigned char> used(grid.width()*grid.height());
    for (unsigned i=0;i<p2::count;++i) {
        const auto& u=t.group.members()[i];
        const auto p=u.motion.to,g=t.expected[i];
        const int dx=p.x-g.x,dy=p.y-g.y;
        radius2=std::max(radius2,unsigned(dx*dx+dy*dy));
        if (u.arrived && std::find(first.begin(),first.end(),i)!=first.end()) ++selected;
        check(!used[p.y*grid.width()+p.x]++,"Duplicate group parking");
        if (u.arrived && t.group.split() && u.bay>=0)
            check(u.bay==p.y*grid.width()+p.x,"Wrong reserved bay");
    }
    std::cout<<"P2 groups_"<<tag<<" count="<<first.size()<<" got="<<selected<<" at="<<at
             <<" passedBefore="<<before<<" doneBefore="<<done<<" yielded="<<t.group.yielding()
             <<" finish="<<s.ticks<<" passed="<<s.passed<<" arrived="<<s.arrived
             <<" maxR2="<<radius2<<" longest="<<s.longest<<" nodes="<<s.expanded
             <<" peak="<<s.peak<<" hash="<<t.hash<<std::endl;
    check(s.gateChanges<=s.gateTrials && s.gateTrials<=p2::count,"Invalid gate alternatives");
    check(t.group.complete() && selected==first.size() && t.passed==p2::count,"Group stranded");
    check(radius2<32*32,"Group missed rally");
    if (tag=="boxed") {
        check(t.group.yielding()>0 && t.group.yielding()<p2::count-1,"Trapped unit never released");
        const auto p=t.group.members()[first.front()].motion.to;
        check(std::abs(p.x-p2::north.x)+std::abs(p.y-p2::north.y)<=3,"Single-unit accuracy");
    }
    if (tag=="parked") check(s.longest<1000,"Dense departure stalled");
    if (tag=="parked" || tag=="south") check(radius2<=25*25,"Overly dispersed parking");
    if (tag=="cross") check(s.ticks<=2769 && s.longest<=535,"Early multi-order queue regressed");
    t.trace.close(); check(bool(t.trace),"Group trace");
    return t.hash;
}
// Trace the reuse path with the same swept clearance, pose, ID and
// gate-accounting checks as full rebuilds. Exercise sliced replanning
// and repeated departures from bays booked by an earlier local edit.
void reuse(const Grid& grid) {
    Trial t(grid,"reuse",flow::Handoff::rebuild);
    const auto& s=t.group.stats();
    std::vector<unsigned> batch,parked,west;
    for (unsigned i=0;i<p2::count;i+=5) batch.push_back(i);
    while (s.ticks<640) t.tick(p2::sliced);
    t.select(batch,p2::north);
    while (s.ticks<1120) t.tick(p2::sliced);
    const auto builds=t.group.builds();
    for (unsigned i=0;i<p2::count;++i) {
        const auto& u=t.group.members()[i];
        if (u.arrived && u.goal==p2::north && parked.size()<12) parked.push_back(i);
        if (!u.assigned && u.motion.to.x<50 && west.size()<12) west.push_back(i);
    }
    check(parked.size()==12 && west.size()==12,"Bad reuse sample");
    t.select(parked,p2::south);
    t.tick(32);
    t.select(west,p2::south);
    for (const Cell goal:{p2::north,p2::south,p2::rally}) {
        const auto end=s.ticks+p2::timeout;
        while (!t.group.complete() && s.ticks<end) t.tick(512);
        check(t.group.complete() && t.group.builds()==builds,"Lost local edit or stalled");
        t.select(parked,goal);
    }
    const auto end=s.ticks+p2::timeout;
    while (!t.group.complete() && s.ticks<end) t.tick(512);
    check(t.group.complete() && t.passed==p2::count && t.group.builds()==builds,
          "Repeated bay departure");
    std::cout<<"P2 reuse finish="<<s.ticks<<" builds="<<builds<<" serial="<<t.group.serial()
             <<" passed="<<t.passed<<" arrived="<<s.arrived<<std::endl;
}
std::uint64_t transit(const Grid& grid,const std::string& tag,unsigned at,bool stress=false) {
    const bool carry=tag.starts_with("carry");
    Trial t(grid,"transit-"+tag,carry?flow::Handoff::carry:flow::Handoff::rebuild);
    const auto& s=t.group.stats();
    std::vector<unsigned> batch,ids;
    for (unsigned i=0;i<p2::count;i+=5) batch.push_back(i);
    while (s.ticks<640) t.tick(p2::sliced);
    t.select(batch,p2::north);
    while (s.ticks<at) t.tick(p2::sliced);
    for (unsigned i=0;i<p2::count && ids.size()<8;++i) {
        const auto& u=t.group.members()[i];
        const auto& m=u.motion;
        if (u.passed && m.from!=m.to && m.part<m.duration && u.exit.size()>=4)
            ids.push_back(i);
    }
    check(ids.size()==8,"Not enough in-flight vehicles");
    const auto builds=t.group.builds();
    t.select(ids,p2::south);
    if (tag=="takeover") {
        t.tick(1);
        t.change(p2::north);
        check(!t.group.split() && !s.retained && !s.diverted,"Stale split counters");
        for (const auto& u:t.group.members()) check(!u.diverting,"Retained an old diversion");
        while (!t.group.complete() && s.ticks<at+p2::timeout) t.tick(p2::sliced);
        check(t.group.complete() && s.passed==p2::count,"Whole-order takeover stalled");
        return t.hash;
    }
    if (stress) {
        t.tick(1);
        t.select(ids,{110,91});
        for (int i=0;i<80;++i) t.tick(32);
    }
    while (!t.group.complete() && s.ticks<at+p2::timeout) t.tick(p2::sliced);
    check(t.group.complete() && s.passed==p2::count && t.group.builds()==builds &&
          s.diverted==ids.size(),"Diversion stalled or rebuilt the split");
    for (auto i:ids) {
        const auto& u=t.group.members()[i];
        const int x=u.motion.to.x-u.goal.x,y=u.motion.to.y-u.goal.y;
        check(!u.diverting && x*x+y*y<32*32,"Stale diversion");
    }
    std::cout<<"P2 transit_"<<tag<<" retained="<<s.retained<<" diverted="<<s.diverted
             <<" finish="<<s.ticks<<" hash="<<t.hash<<std::endl;
    return t.hash;
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2 && argc!=3) return 2;
    std::ifstream source(argv[1]);
    const wi::Grid map(source);
    using namespace wi::p2;
    if (argc==3 && std::string(argv[2])=="--repeat") {
        parkingStudy(map);
        repeatOrder(map,"opening",12);
        repeatOrder(map,"reverse",90);
        repeatOrder(map,"middle",180);
        repeatOrder(map,"late",360);
        const auto q=repeatOrder(map,"quarter",90,4);
        check(q==repeatOrder(map,"again",90,4),"Repeat order replay changed");
        repeatOrder(map,"refQuarter",90,4,1977,sliced,flow::Repeat::legacy);
        repeatOrder(map,"refReverse",90,2,1977,sliced,flow::Repeat::legacy);
        repeatOrder(map,"refOverlap",90,3,1977,sliced,flow::Repeat::legacy);
        repeatOrder(map,"overlap",90,3);
        repeatOrder(map,"mix",90,4,1400);
        repeatOrder(map,"smallBudget",90,2,1977,512);
        repeatOrder(map,"pending",12,4);
        repeatOrder(map,"sixth",135,6);
        repeatOrder(map,"slow",90,4,1977,512);
        repeatOrder(map,"earlyMix",48,4,900);
        supersedeBatch(map);
        return 0;
    }
    if (argc==3) {
        const auto a=groups(map,"live",640,5);
        check(a==groups(map,"replay",640,5),"Group replay changed");
        groups(map,"early",1,2);
        groups(map,"first900",900,5);
        const auto later=groups(map,"first1400",1400,5);
        check(later==groups(map,"repeat1400",1400,5),"Gate alternative replay changed");
        groups(map,"mix760",760,5);
        groups(map,"mix1050",1050,5);
        groups(map,"mix1230",1230,5);
        groups(map,"mix1520",1520,5);
        groups(map,"tight1400",1400,5,256);
        groups(map,"quarter",1280,4);
        groups(map,"third",1977,3);
        groups(map,"parkedSliced",1977,2,512);
        groups(map,"firstWest",640,5);
        groups(map,"cross",640,3);
        groups(map,"replace",700,4);
        groups(map,"burst",640,4,1024);
        groups(map,"boxed",1977,501);
        groups(map,"parked",1977,2);
        groups(map,"south",1977,2);
        groups(map,"join",640,5);
        groups(map,"overlap",900,3);
        groups(map,"hold",180,5);
        groups(map,"late",1400,4);
        groups(map,"single",640,501);
        groups(map,"sliced",750,7,512);
        reuse(map);
        const auto t=transit(map,"live",1120);
        check(t==transit(map,"repeat",1120),"Diversion replay changed");
        transit(map,"mid",1400);
        transit(map,"late",1700);
        transit(map,"superseded",1120,true);
        transit(map,"takeover",1120);
        const auto c=transit(map,"carry",1120);
        check(c==transit(map,"carry-repeat",1120),"Handoff replay changed");
        transit(map,"carry-mid",1400);
        transit(map,"carry-late",1700);
        transit(map,"carry-stress",1120,true);
        return 0;
    }
    {
        std::istringstream input("S....#.\n.....#.\n.....#.\n");
        const wi::Grid small(input);
        const wi::Cell start[]{{0,0}};
        wi::flow::Passage group(small,start);
        group.order({2,0},{4,0},wi::flow::Routes::octile);
        check(!group.retarget({6,1}) && group.serial()==1 && group.retarget({4,1}),
              "Disconnected east island");
        for (int i=0;i<60 && !group.complete();++i) group.tick(2);
        check(group.complete() && group.members()[0].motion.to==wi::Cell{4,1},"Island recovery");
    }
    run(map,"search",{{1,north}});
    run(map,"cross",{{70,north}});
    const auto a=run(map,"live",{{640,north}});
    check(a==run(map,"repeat",{{640,north}}),"Divergent redirect replay");
    check(a==run(map,"full",{{640,north}},full),"Typical redirect slipped past one step");
    run(map,"burst",{{640,north},{641,south},{642,{115,16}}},1024);
    run(map,"closed",{{180,south}},sliced,true);
    run(map,"settled",{{1977,north}});
    run(map,"return",{{640,north},{1060,rally}});
    run(map,"overlap",{{1977,{105,64}}});
    run(map,"zigzag",{{300,north},{590,south},{1001,north},{1300,rally},{1640,south}});
    run(map,"edge",{{1000,{65,64}}});
    run(map,"far",{{1400,{124,120}}});
}
