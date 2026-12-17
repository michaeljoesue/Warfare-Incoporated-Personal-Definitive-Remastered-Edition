#include "wi/watch_rules.hpp"
#include "wi/watch.hpp"
#include <algorithm>
#include <stdexcept>

namespace wi::watch {
namespace {
Operation make(int id,bool manual,bool industry,bool beacon) {
    using enum When;
    using enum Effect;
    Operation op{id,{3,4,industry?5:0},720,108,industry,true,
                 beacon?180u:0u,beacon?1080u:0u,{}};
    // Larger priority runs first. Results are always settled after combat.
    if (!manual) op.rules.push_back({1,balance,signal,102});
    if (beacon) {
        op.rules.push_back({2,occupied,link,op.hold});
        op.rules.push_back({3,after,report,60,2});
        op.rules.push_back({4,expired,defeat,op.deadline,0,80});
    }
    if (industry) op.rules.push_back({5,timer,report,60});
    op.rules.push_back({6,destroyed,defeat,0,0,100});
    op.rules.push_back({7,cleared,victory,0,beacon?2:0,10});
    if (auto problem=validate(op);!problem.empty()) throw std::logic_error(problem);
    return op;
}
bool terminal(Effect e) { return e==Effect::victory || e==Effect::defeat; }
}
const Operation& operation(Mode m) {
    static const std::array levels{make(51,false,false,false),make(52,true,false,false),
                                   make(53,false,true,false),make(54,false,true,true)};
    return levels.at(static_cast<std::size_t>(m));
}
std::string validate(const Operation& op) {
    if (op.id<=0 || !op.interval || op.target<0 || op.target>111 ||
        op.groups[0]<1 || op.groups[1]<1 || op.groups[2]<0 ||
        std::any_of(op.groups.begin(),op.groups.end(),[](int n){return n>5;}) ||
        op.forces()>maximum-guards || op.hold>op.deadline ||
        op.rules.empty() || op.rules.size()>16) return "invalid mission limits";
    std::array<const Rule*,17> table{};
    for (const auto& r:op.rules) {
        if (r.id<1 || r.id>16 || table[r.id]) return "invalid or repeated rule id";
        if (r.condition<When::balance || r.condition>When::expired ||
            r.effect<Effect::signal || r.effect>Effect::defeat ||
            r.required<0 || r.required>16 || (r.condition==When::after && !r.required) ||
            ((r.condition>=When::destroyed)!=terminal(r.effect))) return "invalid rule instruction";
        table[r.id]=&r;
    }
    for (const auto& r:op.rules) {
        std::array<bool,17> seen{};
        for (int id=r.id;id;id=table[id]->required) {
            if (!table[id]) return "missing rule reference";
            if (seen[id]) return "cyclic rule reference";
            seen[id]=true;
        }
    }
    return {};
}

Actions Script::run(const Operation& op,const Facts& f,Step now,bool settlement) {
    if (!now || op.rules.size()>16) throw std::invalid_argument("invalid script step");
    // Read the previous latch set once, so array order never chains actions.
    std::array<const Rule*,16> ready{};
    int n=0;
    for (const auto& r:op.rules) {
        if (r.id<1 || r.id>16 || r.required<0 || r.required>16)
            throw std::invalid_argument("invalid rule index");
        if (terminal(r.effect)!=settlement || done[r.id] || (r.required && !done[r.required])) continue;
        bool fire=false;
        switch (r.condition) {
            case When::balance: fire=f.credits>=0 && Step(f.credits)>=r.value; break;
            case When::timer: fire=now>=r.value; break;
            case When::occupied: fire=f.held>=r.value; break;
            case When::after: fire=now>=done[r.required] && now-done[r.required]>=r.value; break;
            case When::destroyed: fire=f.destroyed; break;
            case When::cleared: fire=f.clear && f.credits>=op.target; break;
            case When::expired: fire=!f.linked && now>=r.value; break;
        }
        if (fire) ready[n++]=&r;
    }
    std::sort(ready.begin(),ready.begin()+n,[](const Rule* a,const Rule* b) {
        return a->priority==b->priority?a->id<b->id:a->priority>b->priority;
    });
    Actions out;
    for (int i=0;i<n;++i) {
        if (out.count==int(out.fired.size())) {
            out.delayed=true;
            ++overloads;
            break;
        }
        const auto& rule=*ready[i];
        done[rule.id]=now;
        out.fired[out.count++]=rule;
        if (settlement) break;
    }
    return out;
}
void Sight::cast(Cell c,int radius) {
    for (int y=std::max(0,c.y-radius);y<=std::min(height-1,c.y+radius);++y)
        for (int x=std::max(0,c.x-radius);x<=std::min(width-1,c.x+radius);++x)
            if (clearShot(c,{x,y},radius)) known[x+y*width]=lit[x+y*width]=true;
}
}
