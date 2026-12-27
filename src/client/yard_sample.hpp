#pragma once
#include "surface_light.hpp"

namespace wi::basin::ui {
// Opt-in study only. Keep the ordinary materials, simulation and saves independent.
struct YardSample {
    struct Data;
    inline static std::shared_ptr<Data> data;
    using Changes=std::array<SDL_Rect,3>;
    struct Slot {
        Materials::Frame image;
        Changes changes{};
    };
    std::list<Slot> frames;
    static void mount(const std::filesystem::path&);
    void controls(double age,bool powered,float night,int pose,bool inhibit,LightArgs&) const;
    Materials::Frame frame(int tier,int pose,int fan,bool hybrid);
};
}
