#pragma once
#include "wi/flow.hpp"

namespace wi::p2 {
// Track the recipients at issue time. A selection change, a paused
// frame or completing a previously committed edge is not a departure.
struct Response {
    std::vector<unsigned> delay;
    unsigned issued=0,total=0,started=0,first=0,half=0,last=0;

    void begin(const flow::Passage& passage,std::span<const unsigned> ids,Cell goal) {
        *this={};
        issued=passage.stats().ticks;
        delay.resize(passage.members().size());
        for (auto i:ids) {
            if (passage.members()[i].goal==goal || delay[i]) continue;
            delay[i]=pending;
            ++total;
        }
    }

    void sample(const flow::Passage& passage) {
        if (started==total || passage.stats().ticks<=issued) return;
        const auto elapsed=passage.stats().ticks-issued;
        for (unsigned i=0;i<delay.size();++i) {
            if (delay[i]!=pending) continue;
            const auto& m=passage.members()[i].motion;
            if (m.part!=1 || m.from==m.to) continue;
            delay[i]=elapsed;
            ++started;
            if (started==1) first=elapsed;
            if (started==(total+1)/2) half=elapsed;
            if (started==total) last=elapsed;
        }
    }
    static constexpr unsigned pending=~0u;
};
} // namespace wi::p2
