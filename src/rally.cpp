#include "wi/counterflow.hpp"
#include <algorithm>
#include <utility>

namespace wi::p3 {
RallyPreview Crossing::preview(const Roster& selected,Cell target) const {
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
    for (const auto& plan:rallies_) if (inYard(plan.target)) {
        // Replacing a pending order will release its shallowest slots.
        // Never release an admitted car's bay, even when selected again.
        const auto released=(plan.members&ids).count();
        for (auto j=released;j<plan.reserved.size();++j) protect(id(plan.reserved[j]));
    }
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
    const auto capacity=unsigned(slots.size());
    if (slots.size()<ids.count()) return {Status::noRoom,ids,std::move(slots),capacity};
    std::sort(slots.begin(),slots.end(),[&](Cell a,Cell b) {
        return std::pair{distance(a),id(a)}<std::pair{distance(b),id(b)};
    });
    slots.resize(ids.count());
    std::stable_sort(slots.begin(),slots.end(),[&](Cell a,Cell b) {
        return depth_[id(a)]<depth_[id(b)];
    });
    return {Status::accepted,ids,std::move(slots),capacity};
}

RallyResult Crossing::rally(const Roster& selected,Cell target) {
    // Recheck at click time. Admission can change eligibility even when
    // the pointer has not moved since the last frame.
    auto choice=preview(selected,target);
    if (choice.status!=RallyStatus::accepted) return {choice.status};
    const auto& ids=choice.eligible;
    auto plans=rallies_;
    for (auto& plan:plans) {
        const auto removed=(plan.members&ids).count();
        plan.members&=~ids;
        plan.reserved.erase(plan.reserved.begin(),plan.reserved.begin()+removed);
    }
    std::erase_if(plans,[](const RallyPlan& p){return p.members.none();});

    plans.push_back({target,ids,std::move(choice.slots)});
    rallies_=std::move(plans);
    return {RallyStatus::accepted,ids};
}
} // namespace wi::p3
