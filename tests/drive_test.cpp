#include "wi/drive.hpp"
#include "wi/world.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace wi;
using namespace wi::drive;
void check(bool ok,const char* why) {
    if (!ok) throw std::logic_error(why);
}

void run(const Grid& g,Profile p,bool closures,std::ofstream& csv) {
    Run a(p),b(p);
    const auto cfg=settings(p);
    int fastest=0,largestYaw=0;
    double minDistance2=100;
    unsigned brakes=0,restored=0;
    for (unsigned n=0;n<5000 && !a.complete();++n) {
        const bool open=!closures || !(n<70 || (n>=165 && n<290) || (n>=590 && n<775));
        const auto prev=a;
        a.advance(open);
        b.advance(open);
        check(a==b,"Non-deterministic motion");
        if (n%53==17) {
            const auto copy=b;
            b=Run(p);
            b=copy;
            ++restored;
        }
        if (!open) check(a.released==prev.released,"Hold released a new car");
        if (prev.owner!=a.owner)
            check(prev.released==prev.passed && prev.batch==4,"Reversed before drain");
        check(a.released[0]==a.passed[0] || a.released[1]==a.passed[1],"Opposing releases");
        for (unsigned i=0;i<total;++i) {
            const auto& c=a.cars[i];
            const auto& old=prev.cars[i];
            const unsigned d=i/perSide,r=i%perSide;
            check(c.position-old.position==c.speed && c.speed>=0 && c.speed<=cfg.cruise &&
                  c.speed-old.speed<=cfg.accel && old.speed-c.speed<=cfg.brake,"Acceleration limit");
            check(std::abs(c.yaw-old.yaw)<=cfg.turn,"Yaw jump");
            check(c.position<=goal(r) && (r<a.released[d] || c.position<=-line),"Passed signal");
            if (r) check(a.cars[i-1].position-c.position>=cfg.gap,"Lane gap");
            if (old.speed>c.speed) ++brakes;
            fastest=std::max(fastest,c.speed);
            largestYaw=std::max(largestYaw,std::abs(c.yaw));
        }
        // Also check the curved, rendered paths between simulation ticks.
        for (int sampleNo=0;sampleNo<=8;++sampleNo) {
            std::array<Pose,total> pos{};
            for (unsigned i=0;i<total;++i) {
                const double at=prev.cars[i].position+a.cars[i].speed*(sampleNo/8.);
                const auto point=pos[i]=sample(i/perSide,at/unit);
                check(g.passable({int(point.x),int(point.y)}),"Guideway intersects terrain");
                for (unsigned j=0;j<i;++j) {
                    const double dx=pos[j].x-point.x,dy=pos[j].y-point.y;
                    minDistance2=std::min(minDistance2,dx*dx+dy*dy);
                }
            }
        }
        csv<<unsigned(p)<<','<<closures<<','<<a.tick<<','<<open<<','<<a.owner<<','<<a.released[0]
           <<','<<a.released[1]<<','<<a.passed[0]<<','<<a.passed[1]<<','<<a.parked<<','
           <<a.stops<<','<<a.longest<<','<<a.cars.front().position<<','<<a.cars.front().speed
           <<','<<a.cars.front().yaw<<'\n';
    }
    check(a.complete() && a.changes==5 && a.passed[0]==perSide && a.passed[1]==perSide,
          "Did not park all batches");
    for (unsigned i=0;i<total;++i)
        check(a.cars[i].position==goal(i%perSide) && !a.cars[i].speed && a.cars[i].arrived,"Parking");
    check(minDistance2>=1 && fastest==cfg.cruise && largestYaw>250 && brakes && restored,
          "Missing gap, speed, turn or braking sample");
    const auto end=a;
    a.advance(true);
    check(a==end,"Completed trial advanced");
    std::cout<<"T03 drive: "<<(p==Profile::brisk?"brisk":"steady")<<" holds="<<closures
             <<" ticks="<<a.tick<<" last_out="<<a.lastPass<<" stops="<<a.stops
             <<" longest="<<a.longest<<" turns="<<a.changes<<" min_gap="<<std::sqrt(minDistance2)
             <<" parked="<<a.parked<<'\n';
}
}
int main(int argc,char** argv) {
    try {
        check(argc==2,"Missing P2.map");
        std::ifstream in(argv[1]);
        const wi::Grid g(in);
        std::ofstream csv("t03-drive.csv");
        csv<<"profile,closures,tick,open,owner,east_sent,west_sent,east_out,west_out,parked,stops,"
              "max_wait,position_1,speed_1,yaw_1\n";
        for (auto p:{wi::drive::Profile::brisk,wi::drive::Profile::steady})
            for (bool closures:{false,true}) run(g,p,closures,csv);
        check(csv.good(),"CSV");
    } catch (const std::exception& ex) {
        std::cerr<<"T03 drive error: "<<ex.what()<<'\n';
        return 1;
    }
}
