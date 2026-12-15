#include "wi/counterflow.hpp"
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

std::uint64_t play(const Grid& map,const std::string& name,Options opts,bool hold=false) {
    std::cout<<"P3 start "<<name<<std::endl;
    Crossing c(map,opts);
    flow::Poses poses;
    poses.reset(c.members());
    const auto& s=c.stats();
    std::ofstream csv("p3-"+name+".csv");
    csv<<"tick,open,owner,draining,inside,turns,east_in,east_out,east_arrived,east_wait,east_head,"
          "west_in,west_out,west_arrived,west_wait,west_head,digest\n";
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
    std::vector<unsigned> stationary(count);
    unsigned long long waited[2]{};
    const bool detailed=name=="balanced" || hold;
    for (unsigned t=1;t<=26000 && !c.complete();++t) {
        if (hold && !closedAt && s.inside>=4) closedAt=t;
        const bool open=!closedAt || t>=closedAt+240;
        if (hold && closedAt && t==closedAt+120) {
            check(!s.inside,"Closure trapped traffic");
            c.batch(8);
        }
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
            if (m.from.y!=row && m.to.y==row && m.part==1) {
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
            }
            check(entered[i]==u.assigned && left[i]==u.passed,"Pass accounting");
            if (u.arrived) check(left[i] && m.to==u.goal && u.exit.empty(),"Wrong bay");
            if (m.from==m.to && !u.arrived && (!d || t>opts.delay)) {
                ++waiting[d]; ++waited[d];
                worst[d]=std::max(worst[d],++stationary[i]);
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
        if (open && !moving && t>opts.delay) ++stalled; else stalled=0;
        check(stalled<16,"Open pass stalled");
        csv<<t<<','<<open<<','<<s.owner<<','<<s.draining<<','<<s.inside<<','<<s.turns;
        for (unsigned d:{0u,1u}) {
            const auto& v=s.side[d];
            check(v.admitted==admitted[d] && v.passed==passed[d] && v.arrived>=done[d] &&
                  v.arrived<=v.passed,"Direction totals");
            done[d]=v.arrived;
            head[d]=stopped[d]?head[d]+1:0;
            peak[d]=std::max(peak[d],head[d]);
            check(waiting[d]==v.waiting && waited[d]==v.waitTicks && worst[d]==v.longest &&
                  head[d]==v.gateWait && peak[d]==v.gatePeak,"Wrong wait accounting");
            csv<<','<<v.admitted<<','<<v.passed<<','<<v.arrived<<','<<v.waiting<<','<<v.gateWait;
        }
        csv<<','<<hash<<'\n';
    }
    csv.close(); check(bool(csv),"P3 CSV");
    check(c.complete() && !inside && s.held==(hold?240u:0u),"P3 did not settle");
    std::fill(cells.begin(),cells.end(),-1);
    for (auto& u:c.members()) {
        check(u.arrived && u.passed && cells[id(u.motion.to)]<0,"Duplicate parking");
        cells[id(u.motion.to)]=1;
    }
    const auto& a=s.side[0]; const auto& b=s.side[1];
    check(a.arrived==opts.east && b.arrived==count-opts.east,"Missing vehicles");
    if (name=="balanced") {
        check(s.ticks<=4000 && s.turns>0 && std::max(a.gatePeak,b.gatePeak)<=160 &&
              std::max(a.longest,b.longest)<=1250,"Default queue delay regression");
    }
    std::cout<<"P3 result_"<<name<<" batch="<<c.options().batch<<" ticks="<<s.ticks<<" turns="<<s.turns
             <<" peak="<<s.peakInside<<" held="<<s.held<<" east="<<a.arrived<<" west="<<b.arrived
             <<" aFirst="<<a.firstPass<<" bFirst="<<b.firstPass<<" aDone="<<a.finish<<" bDone="<<b.finish
             <<" aHead="<<a.gatePeak<<" bHead="<<b.gatePeak<<" aWait="<<a.longest<<" bWait="<<b.longest
             <<" wait="<<a.waitTicks+b.waitTicks<<" hash="<<hash<<std::endl;
    return hash;
}
}

int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    std::ifstream file(argv[1]);
    const Grid map(file);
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
} catch (const std::exception& e) {
    std::cerr<<"P3 failed: "<<e.what()<<std::endl;
    return 1;
}
