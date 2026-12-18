#pragma once
// Traffic scoring shared by both adapters. It sees only positions, so
// neither engine can mark its own homework. One beat is the time a lone
// vehicle of the tested type needs for one straight tile. The engines
// disagree about diagonals (upstream drives them up to 41% faster, as its
// original did; ours keeps ground speed, as its original did), so every
// scene also times the farthest car of each order driving alone.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <string>
#include <utility>
#include <vector>
namespace convoy {
struct Car { int x,y,tx,ty; bool parked() const { return x==tx && y==ty; } };
struct Scene { std::string name; int w=0,h=0; std::vector<std::string> map; std::vector<Car> cars; };
inline bool read(std::istream& in,Scene& s) {
    int n=0;
    if (!(in>>s.name>>s.w>>s.h>>n)) return false;
    s.map.assign(s.h,{}); for (auto& row:s.map) in>>row;
    s.cars.assign(n,{}); for (auto& c:s.cars) in>>c.x>>c.y>>c.tx>>c.ty;
    return bool(in);
}
// Sim needs: perBeat, step(), at(i) -> tile coordinates of the centre.
template<class Sim> double alone(const Scene& s,const Car& c) {
    Scene one=s; one.cars={c};
    Sim sim(one);
    int last=0;
    auto was=sim.at(0);
    for (int t=0;t<500*sim.perBeat && t-last<4*sim.perBeat;++t) {
        sim.step();
        const auto now=sim.at(0);
        if (std::hypot(now.first-was.first,now.second-was.second)>.002f) last=t;
        was=now;
    }
    return double(last)/sim.perBeat;
}
template<class Sim> void run(const Scene& s) {
    Sim sim(s);
    const int n=int(s.cars.size()),beat=sim.perBeat;
    std::vector<std::pair<float,float>> was(n),now(n);
    std::vector<int> still(n),wait(n),last(n);
    for (int i=0;i<n;++i) was[i]=sim.at(i);
    auto home=[&](int i) {
        const auto& c=s.cars[i];
        int group=0; for (const auto& o:s.cars) group+=o.tx==c.tx && o.ty==c.ty;
        const float room=std::ceil(std::sqrt(float(group)))+2;
        return std::abs(now[i].first-c.tx)<=room && std::abs(now[i].second-c.ty)<=room;
    };
    std::vector<double> cost;
    long close=0,pairs=0;
    int t=0,quiet=0;
    for (;t<500*beat && quiet<40*beat;++t) {
        const auto begin=std::chrono::steady_clock::now();
        sim.step();
        cost.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
        bool any=false,all=true;
        for (int i=0;i<n;++i) {
            now[i]=sim.at(i);
            const float d=std::hypot(now[i].first-was[i].first,now[i].second-was[i].second);
            if (d>.002f) { if (!s.cars[i].parked()) wait[i]=std::max(wait[i],still[i]); still[i]=0; last[i]=t; any=true; }
            else ++still[i];
            was[i]=now[i];
            if (!s.cars[i].parked() && (!home(i) || still[i]<4*beat)) all=false;
        }
        quiet=any?0:quiet+1;
        // Bodies half a tile apart are drawn through each other.
        if (t%beat==0) for (int i=0;i<n;++i) for (int j=i+1;j<n;++j) {
            const float d=std::hypot(now[i].first-now[j].first,now[i].second-now[j].second);
            pairs+=d<3; close+=d<.6f;
        }
        if (all) break;
    }
    int cars=0,arrived=0,finish=0,longest=0; double sum=0;
    for (int i=0;i<n;++i) if (!s.cars[i].parked()) {
        ++cars; longest=std::max(longest,wait[i]);
        if (home(i)) { ++arrived; finish=std::max(finish,last[i]); sum+=last[i]; }
    }
    double solo=0;
    std::vector<std::pair<int,int>> seen;
    for (const auto& c:s.cars) {
        const std::pair goal{c.tx,c.ty};
        if (c.parked() || std::find(seen.begin(),seen.end(),goal)!=seen.end()) continue;
        seen.push_back(goal);
        const Car* far=&c;
        auto span=[](const Car& k){ return std::hypot(float(k.x-k.tx),float(k.y-k.ty)); };
        for (const auto& k:s.cars) if (!k.parked() && k.tx==c.tx && k.ty==c.ty && span(k)>span(*far)) far=&k;
        solo=std::max(solo,alone<Sim>(s,*far));
    }
    std::sort(cost.begin(),cost.end());
    std::cout<<s.name<<' '<<arrived<<' '<<cars<<' '<<double(finish)/beat<<' '<<(arrived?sum/arrived/beat:0)
             <<' '<<double(longest)/beat<<' '<<(pairs?100.*close/pairs:0)<<' '
             <<cost[cost.size()*95/100]<<' '<<cost.back()<<' '<<solo<<'\n';
}
// How soon does a moving group obey? Everybody is recalled to the start in
// mid-drive. Delay is the time until a car first gets closer to home.
template<class Sim> void recall() {
    for (int n:{1,12,24}) {
        double sum=0,worst=0; int count=0;
        for (int t=0;t<24;++t) {
            Scene s; s.name="recall"; s.w=s.h=64; s.map.assign(64,std::string(64,'.'));
            for (int i=0;i<n;++i) s.cars.push_back({8+i%6,30+i/6,54,20+t%12});
            Sim sim(s);
            const int when=8*sim.perBeat+t*5;
            for (int k=0;k<when;++k) sim.step();
            std::vector<float> near(n);
            std::vector<int> turned(n);
            auto gap=[&](int i){ const auto p=sim.at(i); return std::hypot(p.first-4,p.second-34); };
            for (int i=0;i<n;++i) { near[i]=gap(i); sim.order(i,4,34); }
            for (int k=1;k<40*sim.perBeat;++k) {
                sim.step();
                for (int i=0;i<n;++i) if (!turned[i]) {
                    const float d=gap(i);
                    if (d<near[i]-.02f) turned[i]=k;
                    near[i]=d;
                }
            }
            for (int v:turned) { if (!v) v=40*sim.perBeat; sum+=v; worst=std::max(worst,double(v)); ++count; }
        }
        std::cout<<"recall-"<<n<<" mean="<<sum/count/Sim::perBeat<<" worst="<<worst/Sim::perBeat<<" beats\n";
    }
}
}
