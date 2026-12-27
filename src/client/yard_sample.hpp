#pragma once
#include "surface_light.hpp"

namespace wi::basin::ui {
// Opt-in study only. Keep the ordinary materials, simulation and saves independent.
struct YardSample {
    struct Data;
    inline static std::shared_ptr<Data> data;
    std::list<Materials::Frame> frames;
    static void mount(const std::filesystem::path&);
    void controls(double age,bool powered,float night,int pose,bool inhibit,LightArgs&) const;
    Materials::Frame frame(int tier,int pose,int fan,bool hybrid);
};
}
