#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <string_view>
#include <vector>
#include <utility>

namespace wi::client {
// Record durations only, never keystrokes or pointer coordinates. Latency
// ends at the next present return, not at physical display scanout.
class PassMetrics {
    using Time=std::uint64_t;
    std::ofstream file_;
    std::vector<Time> intervals_;
    Time last_=0,input_=0;
    unsigned count_=0;
public:
    bool active() const { return file_.is_open(); }
    bool begin(const std::filesystem::path& path) {
        std::error_code ec;
        if (active() || std::filesystem::exists(path,ec) || ec) return false;
        return begin(std::ofstream(path));
    }
    bool begin(std::ofstream file) {
        if (active() || !file.is_open()) return false;
        file_=std::move(file);
        count_=0; last_=input_=0;
        intervals_.clear();
        file_<<"phase,frame,interval_ns,events_ns,simulation_ns,draw_ns,present_ns,"
               "input_to_present_ns,scene,tick,selected,moving,waiting,parked,orders,paused\n";
        return true;
    }
    bool finish() {
        file_.close();
        return !file_.fail();
    }
    void input(Time stamp) { if (!input_) input_=stamp; }
    template<class View>
    void record(const View& v,std::string_view phase,Time start,Time now,Time sim,Time drawn,Time end) {
        if (!active()) return;
        const Time delta=last_?start-last_:end-start;
        last_=start;
        intervals_.push_back(delta);
        file_<<phase<<','<<++count_<<','<<delta<<','<<now-start<<','<<sim-now<<','
             <<drawn-sim<<','<<end-drawn<<','<<(input_ && input_<=end?end-input_:0)<<',';
        input_=0;
        const auto fleet=[&](auto members) {
            unsigned moving=0,waiting=0,parked=0;
            for (const auto& car:members) {
                if (car.arrived) ++parked;
                else if (car.motion.from!=car.motion.to) ++moving;
                else if (car.wait) ++waiting;
            }
            file_<<moving<<','<<waiting<<','<<parked<<',';
        };
        if constexpr (requires { v.column; }) {
            file_<<"P2,"<<v.column.stats().ticks<<','<<v.selected.count()<<',';
            fleet(v.column.members());
            file_<<v.column.serial()<<','<<v.clock.suspended();
        } else if (v.driveLab.visible) {
            const auto& run=v.driveLab.run();
            unsigned moving=0;
            for (const auto& c:run.cars) if (c.speed) ++moving;
            file_<<"drive,"<<run.tick<<",1,"<<moving<<','<<run.cars.size()-run.parked-moving
                 <<','<<run.parked<<",0,"<<(v.driveLab.paused || !v.driveLab.focused);
        } else {
            file_<<"P3,"<<v.traffic.stats().ticks<<','<<v.selection.ids.count()<<',';
            fleet(v.traffic.members());
            file_<<v.traffic.rallies().size()<<','<<v.clock.suspended();
        }
        file_<<'\n';
    }
    Time percentile(unsigned percent) const {
        if (intervals_.empty()) return 0;
        auto sorted=intervals_;
        std::sort(sorted.begin(),sorted.end());
        return sorted[(sorted.size()*percent-1)/100];
    }
};
} // namespace wi::client
