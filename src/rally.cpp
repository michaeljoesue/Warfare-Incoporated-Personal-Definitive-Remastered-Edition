#include "wi/counterflow.hpp"
#include <algorithm>
#include <utility>

namespace wi::p3 {
RallyResult Crossing::rally(const Roster& selected,Cell target) {
    using Status=RallyStatus;
    if (selected.none()) return {Status::empty};
    const unsigned d=target.y<row?0u:1u;
    const auto inYard=[&](Cell p) {
        return d?(p.x<=mouth[0] && p.y>row):(p.x>=mouth[1] && p.y<row);
    };
    if (!grid_->contains(target) || !inYard(target) || depth_[id(target)]<12)
        return {Status::invalid};
    Roster ids;
    bool sameSide=false;
    for (unsigned i=0;i<count;++i) if (selected[i] && side(i)==d) {
        sameSide=true;
        if (!units_[i].assigned) ids.set(i);
    }
    if (ids.none()) return {sameSide?Status::committed:Status::wrongSide};

    // Work on a copy until the entire new group fits. A replacement
    // releases only unassigned spaces from the superseded orders.
    auto plans=rallies_;
    for (auto& plan:plans) {
        const auto removed=(plan.members&ids).count();
        plan.members&=~ids;
        plan.reserved.erase(plan.reserved.begin(),plan.reserved.begin()+removed);
    }
    std::erase_if(plans,[](const RallyPlan& p){return p.members.none();});

    // Independent queues may share roads, but cannot park on each
    // other's paths. Protect both ancestors and descendants of each bay.
    // Within a queue we allocate deepest first in actual admission order.
    std::vector<bool> bay(depth_.size()),path(depth_.size());
    const int root=id(exitCell(d));
    const auto protect=[&](int k) {
        bay[k]=true;
        for (;k!=root && !path[k];k=parent_[k]) path[k]=true;
    };
    for (int k:bays_[d]) protect(k);
    for (const auto& plan:plans) if (inYard(plan.target))
        for (Cell p:plan.reserved) protect(id(p));
    for (unsigned i=0;i<count;++i)
        if (side(i)==d && units_[i].assigned) protect(units_[i].bay);

    std::vector<Cell> slots;
    const auto distance=[&](Cell p) {
        const int x=p.x-target.x,y=p.y-target.y;
        return x*x+y*y;
    };
    for (int y=target.y-rallyRadius;y<=target.y+rallyRadius;++y)
        for (int x=target.x-rallyRadius;x<=target.x+rallyRadius;++x) {
            const Cell p{x,y};
            if (!grid_->contains(p) || !inYard(p) || distance(p)>rallyRadius*rallyRadius) continue;
            int k=id(p);
            if (depth_[k]<12 || path[k]) continue;
            while (k!=root && !bay[k]) k=parent_[k];
            if (k==root) slots.push_back(p);
        }
    if (slots.size()<ids.count()) return {Status::noRoom};
    std::sort(slots.begin(),slots.end(),[&](Cell a,Cell b) {
        return std::pair{distance(a),id(a)}<std::pair{distance(b),id(b)};
    });
    slots.resize(ids.count());
    std::stable_sort(slots.begin(),slots.end(),[&](Cell a,Cell b) {
        return depth_[id(a)]<depth_[id(b)];
    });
    plans.push_back({target,ids,std::move(slots)});
    rallies_=std::move(plans);
    return {Status::accepted,ids};
}
} // namespace wi::p3
