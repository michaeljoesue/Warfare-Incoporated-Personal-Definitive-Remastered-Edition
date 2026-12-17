#include "wi/atlas.hpp"
#include <iostream>
#include <chrono>
#include <stdexcept>
using namespace wi::atlas;
int main() {
    int id,w,h,n;
    while (std::cin>>id>>w>>h>>n) {
        if (w<1 || h<1 || w>256 || h>256) return 2;
        std::vector<std::string> rows(h);
        for (auto& row:rows) if (!(std::cin>>row) || int(row.size())!=w) return 3;
        Navigator nav{Terrain(rows)};
        for (int q=0;q<n;++q) {
            int x,y,a,b;
            if (!(std::cin>>x>>y>>a>>b)) return 4;
            const auto start=std::chrono::steady_clock::now();
            const Route route=nav.plan(centre(x,y),centre(a,b));
            const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now()-start).count();
            std::cerr<<id<<','<<q<<','<<ns<<'\n';
            std::cout<<id<<' '<<q;
            for (auto p:route.path) std::cout<<' '<<p.x<<' '<<p.y;
            std::cout<<'\n';
        }
    }
}
