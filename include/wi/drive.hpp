#pragma once
#include <array>
#include <cstdint>

namespace wi::drive {
// Separate T03.30 experiment. Longitudinal position and speed are integer
// 1/256 cells and 1/256 cells per 80 ms tick. Yaw is in tenths of a degree.
inline constexpr int unit=256,spacing=384,line=12*unit;
inline constexpr unsigned perSide=12,total=2*perSide;
enum class Profile : std::uint32_t { brisk=0x03300001,steady=0x03300002 };
struct Tune {
    int cruise,accel,brake,turn,gap;
};
constexpr Tune settings(Profile rule) {
    return rule==Profile::brisk?Tune{84,7,11,34,336}:Tune{68,4,7,24,376};
}
constexpr int goal(unsigned rank) { return 30*unit-int(rank)*spacing; }

struct Car {
    int position=0,speed=0,yaw=0;
    unsigned wait=0,longest=0,stops=0,arrived=0;
    bool operator==(const Car&) const = default;
};
struct Pose { double x,y,degrees; };
Pose sample(unsigned side,double progress);

struct Run {
    explicit Run(Profile p=Profile::brisk);
    Profile profile;
    std::array<Car,total> cars{};
    std::array<unsigned,2> released{},passed{};
    unsigned tick=0,owner=0,batch=0,changes=0,parked=0;
    unsigned lastPass=0,stops=0,longest=0;
    bool complete() const { return parked==total; }
    void advance(bool open);
    bool operator==(const Run&) const = default;
};
} // namespace wi::drive
