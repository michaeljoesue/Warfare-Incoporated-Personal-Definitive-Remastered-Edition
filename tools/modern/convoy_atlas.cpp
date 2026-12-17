#include "convoy.hpp"
#include "wi/basin.hpp"
#include <stdexcept>
namespace {
namespace b=wi::basin;
struct Sim {
    static constexpr int perBeat=16;
    b::World world=b::World::start(2);
    std::vector<int> ids;
    explicit Sim(const convoy::Scene& s) {
        if (s.w!=b::width || s.h!=b::height) throw std::runtime_error("map size");
        world.fog=0;
        for (int y=0;y<s.h;++y) for (int x=0;x<s.w;++x) world.rock[b::cell(x,y)]=s.map[y][x]!='.';
        for (const auto& c:s.cars) {
            const int id=world.spawn(0,b::broadsword,b::cell(c.x,c.y));
            if (!id) throw std::runtime_error("unit refused in "+s.name);
            ids.push_back(id);
        }
        for (std::size_t i=0;i<s.cars.size();++i)
            if (!s.cars[i].parked() && world.direct(ids[i],b::cell(s.cars[i].tx,s.cars[i].ty)))
                throw std::runtime_error("order refused in "+s.name);
    }
    void step() { world.step(); }
    std::pair<float,float> at(int i) const {
        const auto& a=*world.get(ids[i]);
        const float f=a.next>=0?float(a.motion.fraction(0)):0;
        return {b::col(a.pos)+(a.next>=0?(b::col(a.next)-b::col(a.pos))*f:0),
                b::row(a.pos)+(a.next>=0?(b::row(a.next)-b::row(a.pos))*f:0)};
    }
};
}
int main() {
    convoy::Scene s;
    while (convoy::read(std::cin,s)) convoy::run<Sim>(s);
}
