#pragma once
#include "p3_selection.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace wi::client::cross {
// Absolute simulation ticks, including any delayed start. A tick of zero
// denotes an event which has not occurred, even if the convoy is paused.
struct Journey {
    unsigned passed=0,parked=0,wait=0,peak=0;
    bool operator==(const Journey&) const = default;
};

struct Milestone {
    unsigned count=0,first=0,last=0;
    void include(unsigned tick) {
        if (!tick) return;
        ++count;
        if (!first || tick<first) first=tick;
        last=std::max(last,tick);
    }
    unsigned completeAt(unsigned size) const { return count==size?last:0; }
    bool operator==(const Milestone&) const = default;
};

struct TransitTotals {
    unsigned size=0,peak=0;
    std::uint64_t wait=0;
    Milestone passed,parked;
    // Each step is 8 hundredths of one game second. Round only once,
    // after including all selected members, even those with no wait.
    std::uint64_t meanCs() const { return size?(wait*8+size/2)/size:0; }
    bool operator==(const TransitTotals&) const = default;
};

struct TransitLog {
    std::array<Journey,p3::count> cars{};
    void record(unsigned i,const p3::Crossing& traffic) {
        auto& trip=cars[i];
        const auto& car=traffic.members()[i];
        const auto now=traffic.stats().ticks;
        if (!trip.passed && car.passed) trip.passed=now;
        if (!trip.parked && car.arrived) trip.parked=now;
        const auto& stop=traffic.stop(i);
        trip.wait=stop.total;
        trip.peak=stop.longest;
    }
    TransitTotals sum(const Members& ids) const {
        TransitTotals out;
        for (unsigned i=0;i<p3::count;++i) if (ids[i]) {
            const auto& trip=cars[i];
            ++out.size;
            out.wait+=trip.wait;
            out.peak=std::max(out.peak,trip.peak);
            out.passed.include(trip.passed);
            out.parked.include(trip.parked);
        }
        return out;
    }
};
} // namespace wi::client::cross
