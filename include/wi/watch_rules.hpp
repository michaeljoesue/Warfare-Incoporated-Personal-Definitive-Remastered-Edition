#pragma once
#include "wi/cell.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace wi::watch {
using Step=std::uint64_t;
enum class Mode { delivery, manual, passes, beacon };
enum class Side { west, east };
enum class Outcome { active, won, lost };
inline constexpr int width=25,height=13,beat=18,guards=3,maximum=15;
inline constexpr Cell relay{4,6},line{9,6},outpost{11,4};

enum class When { balance, timer, occupied, after, destroyed, cleared, expired };
enum class Effect { signal, link, report, victory, defeat };
struct Rule {
    int id;
    When condition;
    Effect effect;
    Step value=0;
    int required=0;
    int priority=0;
    bool operator==(const Rule&) const=default;
};
struct Operation {
    int id;
    std::array<int,3> groups;
    Step interval;
    int target;
    bool industrial,refog;
    Step hold,deadline;
    std::vector<Rule> rules;
    int forces() const { return groups[0]+groups[1]+groups[2]; }
    int rounds() const { return groups[2]?3:2; }
    bool operator==(const Operation&) const=default;
};
const Operation& operation(Mode mode);
std::string validate(const Operation& op);
struct Facts {
    int credits;
    Step held;
    bool linked,destroyed,clear;
};
struct Actions {
    std::array<Rule,4> fired{};
    int count=0;
    bool delayed=false;
};
struct Script {
    std::array<Step,17> done{};
    int overloads=0;
    Actions run(const Operation& op,const Facts& facts,Step now,bool settlement);
    bool operator==(const Script&) const=default;
};
// The mission and skirmish share the same bounded reveal and obstruction
// test. Each world supplies its own dimensions, occlusion and memory.
template<class Clear,class Mark>
void reveal(Cell c,int radius,int cols,int rows,Clear clear,Mark mark) {
    for (int y=c.y-radius;y<=c.y+radius;++y) for (int x=c.x-radius;x<=c.x+radius;++x)
        if (x>=0 && y>=0 && x<cols && y<rows && clear(c,Cell{x,y},radius))
            mark(x+y*cols);
}
struct Sight {
    std::array<bool,width*height> known{},lit{};
    static bool inside(Cell c) { return c.x>=0 && c.y>=0 && c.x<width && c.y<height; }
    bool visible(Cell c) const { return inside(c) && lit[c.x+c.y*width]; }
    bool explored(Cell c) const { return inside(c) && known[c.x+c.y*width]; }
    void cast(Cell src,int radius);
    bool operator==(const Sight&) const=default;
};
}
