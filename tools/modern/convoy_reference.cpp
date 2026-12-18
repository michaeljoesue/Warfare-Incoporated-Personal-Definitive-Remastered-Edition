// Standalone adapter to the pinned upstream engine. No WI headers but the
// position scorer, and no linked WI code.
#include "convoy.hpp"
#include "game/world.hpp"
#include <memory>
#include <stdexcept>
namespace {
using namespace d2k::game;
const Rules& rules() {
    static const auto types=[] {
        auto p=std::make_unique<d2k::formats::Templates>();
        // A plain two pixel per tick vehicle: 16 ticks a tile, like ours.
        auto& t=p->bin.units[0];
        t.hitPoints=1000; t.speed=2u<<16; t.unitRotationSpeed=0; t.primaryWeapon=-1; t.secondaryWeapon=-1;
        t.sightRadius=4; t.ownerHouse=255; t.deathExplosion=-1; t.muzzleFlashExplosion=-1; t.customDeathSound=~0u;
        p->bin.unitCount=1; p->bin.unitGroupCount=1;
        return p;
    }();
    static const Rules r=[] { Rules x{}; x.templates=types.get(); x.unlimitedObjects=true; return x; }();
    return r;
}
struct Sim {
    static constexpr int perBeat=16;
    std::unique_ptr<World> world;
    std::vector<int> ids;
    explicit Sim(const convoy::Scene& s):world(std::make_unique<World>(s.w,s.h,rules())) {
        world->setModernMovement(true);
        for (int y=0;y<s.h;++y) for (int x=0;x<s.w;++x)
            world->cell(x,y).flags=s.map[y][x]=='.'?cell_flags::kDriveOn:0;
        for (const auto& c:s.cars) {
            const int id=world->addUnit(0,0,c.x,c.y,c.x,c.y);
            if (id<0) throw std::runtime_error("unit refused in "+s.name);
            ids.push_back(id);
        }
        for (std::size_t i=0;i<s.cars.size();++i)
            if (!s.cars[i].parked()) world->orderMove(0,ids[i],s.cars[i].tx,s.cars[i].ty);
    }
    void order(int i,int x,int y) { world->orderMove(0,ids[i],x,y); }
    void step() { world->tick(); }
    std::pair<float,float> at(int i) const {
        const auto& u=*world->unit(0,ids[i]);
        return {float(u.posX/65536./32-.5),float(u.posY/65536./32-.5)};
    }
};
}
int main(int argc,char** argv) {
    if (argc>1 && std::string(argv[1])=="recall") { convoy::recall<Sim>(); return 0; }
    convoy::Scene s;
    while (convoy::read(std::cin,s)) convoy::run<Sim>(s);
}
