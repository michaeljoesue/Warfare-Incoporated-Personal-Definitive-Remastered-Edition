#pragma once
#include "wi/flow.hpp"
#include <algorithm>

namespace wi::p2 {
// One sample per completed logical tick. A stationary vehicle belongs to
// exactly one queue. Contact includes the incoming and outgoing gate edges,
// so different vehicles may have contact in the same tick.
struct QueueTimes {
    unsigned west=0,contact=0,gate=0,unbooked=0,launch=0;
    unsigned yielding=0,yieldWait=0;
    bool atRest=false,givingWay=false;

    void sample(const flow::Member& u,Cell entry) {
        const auto& m=u.motion;
        const bool still=m.from==m.to;
        if (atRest && !u.arrived) givingWay=true;
        atRest=u.arrived;
        if (givingWay) {
            ++yielding;
            if (still && !u.arrived) ++yieldWait;
            if (u.arrived) givingWay=false;
        }
        if (m.from==entry || m.to==entry) ++contact;
        if (!still || u.arrived) return;
        if (m.to==entry) ++gate;
        else if (!u.passed) ++west;
        else if (u.bay<0) ++unbooked;
        else ++launch;
    }

    unsigned stopped() const { return west+gate+unbooked+launch; }
};

// Live state at the end of a tick. Only members waiting on the exit
// side of a split receive a parking marker. Giving way can overlap
// either queue, and includes moving vehicles as well.
struct ParkingStatus {
    bool waiting=false,booked=false,yielding=false;
};
struct ParkingTotals {
    unsigned unbooked=0,booked=0,yielding=0,next=0,longest=0;
};

// Reset just after an accepted command. Cars deliberately sent away
// have already lost their arrival flag. Only a later forced departure
// from a parked position counts as yielding.
struct QueueWatch {
    std::vector<QueueTimes> units;
    unsigned issued=0,last=0;
    void begin(const flow::Passage& group) {
        issued=last=group.stats().ticks;
        units.assign(group.members().size(),{});
        for (std::size_t i=0;i<units.size();++i)
            units[i].atRest=group.members()[i].arrived;
    }
    ParkingStatus status(const flow::Passage& group,std::size_t i) const {
        if (units.empty() || !group.split()) return {};
        const auto& u=group.members()[i];
        return {u.passed && !u.arrived && u.motion.from==u.motion.to,
                u.bay>=0,units[i].givingWay};
    }
    ParkingTotals parking(const flow::Passage& group) const {
        ParkingTotals total;
        for (std::size_t i=0;i<units.size();++i) {
            const auto& q=units[i];
            total.longest=std::max(total.longest,q.unbooked+q.launch);
            const auto state=status(group,i);
            total.yielding+=state.yielding;
            if (!state.waiting) continue;
            if (!state.booked) { ++total.unbooked; continue; }
            ++total.booked;
            const auto start=group.members()[i].launch;
            if (start>last && (!total.next || start-last<total.next)) total.next=start-last;
        }
        return total;
    }
    void sample(const flow::Passage& group) {
        if (units.empty() || last==group.stats().ticks) return;
        last=group.stats().ticks;
        for (std::size_t i=0;i<units.size();++i)
            units[i].sample(group.members()[i],group.entry());
    }
};
} // namespace wi::p2
