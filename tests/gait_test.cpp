#include "wi/quicksave.hpp"
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
using namespace wi;
using namespace wi::ux;
constexpr auto tick=StepClock::period;
constexpr View full{{0,0,1080,612},{30,17},{0,0},36};
void check(bool ok,const char* why) {
    if (!ok) { std::cerr<<"FAIL "<<why<<'\n'; std::exit(1); }
}
void support() {
    // A held key must not drag a planted boot through a full frame.
    Gait g;
    g.reset(0);
    double error=0;
    for (unsigned k=0;k<4800;++k) {
        g.phase=k*Gait::stride/4800;
        g.travel=1;
        const auto f=g.pose(1);
        const bool right=f.slot>=4;
        const auto foot=shoe(f,right);
        const double planted=(right?.75:.25)*Gait::stride/Gait::cell;
        check(foot.lift==0,"Planted foot lifted");
        error=std::max(error,std::abs(double(g.phase)/Gait::cell+foot.forward-planted));
    }
    std::cout<<"T03.6 straight support anchor max cell error="<<error<<'\n';
    check(error<.01001,"Support anchor drift");
}
void unit() {
    Gait g;
    g.reset(0);
    unsigned distance=0;
    for (unsigned dir=0;dir<8;++dir) {
        const auto delta=compass[dir];
        const bool diag=delta.x && delta.y;
        const int total=diag?4:3;
        for (int n=1;n<=total;++n) {
            const auto old=g.pose(1);
            g.begin({{5,5},{5+delta.x,5+delta.y},n,total});
            check(g.pose(0).facing==dir,"Compass");
            if (old.walking()) check(old.slot==g.pose(0).slot,"Foot phase reset at a turn");
        }
        distance+=diag?Gait::diagonal:Gait::cell;
        check(g.phase==distance%Gait::stride,"Distance drift");
    }
    const auto mark=g.phase;
    for (int i=0;i<300;++i) {
        g.rest(true);
        check(g.phase==mark && g.pose(1).slot==0,"Stepping while blocked");
    }
    unsigned gaps=0,left=0,right=0,straight=0,quiet=0;
    for (int n=0;n<10000;++n) {
        const auto facing=g.facing;
        const auto active=g.idle;
        g.rest(false);
        if (!active) ++quiet;
        if (!active && g.idle) {
            check(quiet>=50 && quiet<=100,"Idle interval");
            quiet=0; ++gaps;
            const auto turn=(g.facing+8-facing)%8;
            check(turn==0 || turn==1 || turn==7,"Idle turn");
            left+=turn==7; right+=turn==1; straight+=turn==0;
            check(g.pose(1).slot==0,"Idle missed neutral pose");
        }
        if (active==12) check(!g.idle && !g.pose(1).slot,"Idle loop");
        check(g.phase==mark,"Idle consumed walking distance");
    }
    check(gaps>90 && left && right && straight,"Idle coverage");
    g.begin({{2,2},{3,2},1,3});
    check(g.pose(0).slot==1+mark/(Gait::stride/6) && !g.idle,"Restart phase");
}

struct State {
    Session sim;
    Squad team;
    TrialView camera{{0,2.2},2.125,true};
    Nanoseconds now=0;
    explicit State(const Grid& g):sim(g),team(g) { sim.reset(0); }
    void advance(Nanoseconds delta=tick) { now+=delta; team.advance(sim.update(now)); }
    std::string bytes() const { return QuickSave::encode(sim,team,camera); }
};
void compare(State& a,State& b) {
    check(a.bytes()==b.bytes(),"Reload state drift");
    const auto x=a.team.compose(full,true),y=b.team.compose(full,true);
    for (unsigned i=0;i<a.team.slots();++i) {
        check(a.team.feet(i,true)==b.team.feet(i,true),"Reload foot drift");
        check(x.radar[i].x==y.radar[i].x && x.radar[i].y==y.radar[i].y,"Reload center drift");
    }
}
void restore(State& a,State& b) {
    b.now+=1'000*tick;
    check(QuickSave::decode(a.bytes(),b.sim,b.team,b.camera,b.now)==SaveResult::ok,"Load infantry");
    compare(a,b);
}
void march(const Grid& g) {
    State a(g),b(g);
    check(a.team.march(g),"March order");
    a.advance(tick/3);
    restore(a,b);
    unsigned turns=0,seen=0,frames=0,arrived=0,old=8;
    for (int i=1;i<=300;++i) {
        a.advance(); b.advance(); compare(a,b);
        check(!a.team.dispatch()->failed(),"March cannot reserve route");
        if (i%11==0 || i==1 || i==2) restore(a,b);
        const auto feet=a.team.feet(0,true);
        if (feet.walking()) {
            seen|=1u<<feet.facing;
            frames|=1u<<(feet.slot-1);
            if (old!=feet.facing) { old=feet.facing; ++turns; }
        }
        if (!arrived && a.team.fleet()->state()==traffic::State::ready &&
            !a.team.dispatch()->pending()) arrived=i;
    }
    std::cout<<"T03.6 march directions="<<seen<<" frames="<<frames
             <<" turns="<<turns<<" arrival="<<arrived<<'\n';
    check(seen==255 && frames==63 && arrived,"Incomplete march");
    check(a.team.fleet()->lane(0).current.to==Cell{2,7} && !a.team.feet(0,true).walking(),"March endpoint");
}

void rates(const Grid& g) {
    State ref(g);
    check(ref.team.march(g),"Control march");
    std::vector<std::string> samples;
    std::vector<std::array<FootPose,4>> poses;
    auto frameAt=[](const Squad& team) {
        std::array<FootPose,4> result{};
        for (unsigned i=0;i<4;++i) result[i]=team.feet(i,true);
        return result;
    };
    const auto time=[](unsigned n) { return tick*3*n+(n%4)*17'000'000ULL; };
    for (unsigned i=1;i<=60;++i) {
        ref.advance(time(i)-ref.now);
        samples.push_back(ref.bytes());
        poses.push_back(frameAt(ref.team));
    }
    for (int hz:{30,60,120,144,165}) for (int speed:{1,2}) {
        State a(g);
        check(a.team.march(g),"Timed march");
        a.sim.clock.doubleSpeed(speed==2,0);
        unsigned frame=1;
        for (unsigned n=1;n<=samples.size();++n) {
            const Nanoseconds end=time(n)/speed;
            while (frame*1'000'000'000ULL/hz<end) {
                a.advance(frame*1'000'000'000ULL/hz-a.now);
                const auto before=a.team.gait(0);
                (void)a.team.compose(full,true);
                auto zoom=full; zoom.pixelsPerCell=93; zoom.origin={3,4};
                (void)a.team.compose(zoom,false);
                check(before==a.team.gait(0),"Camera consumed phase");
                ++frame;
            }
            a.advance(end-a.now);
            check(frameAt(a.team)==poses[n-1],"Refresh rate changed interpolated pose");
            a.sim.clock.doubleSpeed(false,end);
            check(a.bytes()==samples[n-1],"Refresh rate changed state");
            a.sim.clock.doubleSpeed(speed==2,end);
        }
    }
    std::cout<<"T03.6 rates 30/60/120/144/165 at 1x and 2x matched 600 samples\n";
}
void blocked(const Grid& g) {
    State a(g),b(g);
    check(a.team.mode(g,true,false,false,true) && a.team.gate(),"Gate");
    check(a.team.order(g,{24,5},false)==Result::accepted,"Gate order");
    const auto phase=a.team.gait(0).phase;
    for (int i=0;i<150;++i) {
        a.advance();
        check(!a.team.feet(0,true).slot && a.team.gait(0).phase==phase,"Marching at closed gate");
    }
    check(a.team.gate(),"Reopen");
    for (int n=0;n<12;++n) a.advance();
    a.advance(tick/2);
    const auto foot=a.team.feet(0,true);
    check(foot.walking(),"No movement after gate opened");
    a.sim.clock.pause(true,a.now);
    restore(a,b); a.advance(tick*80); b.advance(tick*2); compare(a,b);
    check(foot==a.team.feet(0,true),"Pause changed gait");
    a.sim.clock.pause(false,a.now);
    a.team.stop();
    for (int n=0;n<12;++n) a.advance();
    check(!a.team.feet(0,true).slot,"Did not settle on stance zero");
    // Issuing a command from rest on either half of the old movement
    // cadence must not waste a whole logic step.
    for (unsigned idle:{1u,2u}) {
        State waiting(g);
        check(waiting.team.mode(g,true,false,false,true),"Rest setup");
        waiting.advance(tick*idle);
        check(waiting.team.order(g,{8,6},false)==Result::accepted,"Wake command");
        waiting.advance();
        check(waiting.team.dispatch()->slices()>0,"First step after idle lost");
    }
}
void crossing(const Grid& g) {
    State a(g),b(g);
    check(a.team.mode(g,true,true,true,true),"Twelve walkers");
    a.team.armSplit();
    bool rolling=false;
    for (int n=0;n<270;++n) {
        a.advance();
        if (a.team.dispatch()->rolling() && !rolling) { restore(a,b); rolling=true; }
        else if (rolling) { b.advance(); compare(a,b); }
    }
    check(rolling && a.team.fleet()->state()==traffic::State::ready &&
          a.team.fleet()->lane(9).current.to==Cell{23,11},"Twelve walker handover");
    std::cout<<"T03.6 twelve walkers, reroute save and continuation passed\n";
}
}
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::ifstream file(argv[1]);
    const Grid map(file);
    support(); unit(); march(map); rates(map); blocked(map); crossing(map);
    std::cout<<"T03.6 gait passed\n";
}
