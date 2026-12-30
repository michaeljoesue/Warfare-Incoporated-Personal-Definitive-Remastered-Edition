#pragma once
#include "wi/basin.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <memory>

namespace wi::basin::ui {
// Presentation only. Never used by World, map I/O or the route planner.
enum class Biome { grass, snow, desert };
constexpr std::array biomes{Biome::grass,Biome::snow,Biome::desert};
constexpr Biome nextBiome(Biome b) { return biomes[(int(b)+1)%biomes.size()]; }
constexpr const char* terrainName(Biome b) {
    return b==Biome::grass?"GRASSLAND":b==Biome::snow?"SNOW":"DESERT";
}
class Terrain {
    struct Layer;
    std::array<std::shared_ptr<Layer>,biomes.size()> layers;
public:
    static constexpr int detailSide=512;
    static void prime(Biome,unsigned config);
    bool draw(SDL_Renderer*,const World&,const SDL_FRect&,Biome,SDL_FRect visible={},bool packed=false,unsigned config=0);
    Uint32 color(Biome,int cell) const;
    Uint32 receiver(Biome,int x,int y) const;
};
}
