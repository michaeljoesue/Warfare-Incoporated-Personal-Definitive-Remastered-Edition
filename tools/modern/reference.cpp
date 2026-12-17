// Standalone adapter to the pinned upstream engine. No WI headers or linked WI code.
#include "game/world.hpp"
#include <iostream>
#include <chrono>
#include <memory>
#include <vector>
#include <stdexcept>
#include <utility>

namespace d2k::game {
struct WorldTestAccess {
    static bool plan(World& world, Unit& u) { return world.modernPlan(u); }
};
}
int main() {
    using namespace d2k::game;
    // Even an empty map initializes build icons through the template table.
    // No original data or unit definitions are needed by the static planner.
    const auto empty=std::make_unique<d2k::formats::Templates>();
    Rules rules{};
    rules.templates=empty.get();
    int id, w, h, n;
    while (std::cin>>id>>w>>h>>n) {
        auto world=std::make_unique<World>(w,h,rules);
        world->setModernMovement(true);
        for (int y=0;y<h;++y) {
            std::string row;
            if (!(std::cin>>row) || int(row.size())!=w) return 2;
            for (int x=0;x<w;++x)
                world->cell(x,y).flags=row[x]=='.'?cell_flags::kDriveOn:0;
        }
        for (int q=0;q<n;++q) {
            int x,y,tx,ty;
            if (!(std::cin>>x>>y>>tx>>ty)) return 3;
            const auto start=std::chrono::steady_clock::now();
            std::vector<std::pair<int,int>> path{{x,y}};
            Unit u{};
            while ((x!=tx || y!=ty) && int(path.size())<=w*h) {
                u.blockFromX=x; u.blockFromY=y;
                u.posX=tileCentre(x); u.posY=tileCentre(y);
                u.targetX=tx; u.targetY=ty;
                if (!WorldTestAccess::plan(*world,u) || !u.mm.wpCount) break;
                for (int i=0;i<int(u.mm.wpCount);++i)
                    path.emplace_back(u.mm.wpX[i],u.mm.wpY[i]);
                if (path.back()==std::pair{x,y}) break;
                x=path.back().first; y=path.back().second;
                if (!(u.mm.flags&ModernMotion::kPartial)) break;
            }
            const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now()-start).count();
            std::cerr<<id<<','<<q<<','<<ns<<'\n';
            std::cout<<id<<' '<<q;
            for (auto [a,b]:path) std::cout<<' '<<32*a+16<<' '<<32*b+16;
            std::cout<<'\n';
        }
    }
}
