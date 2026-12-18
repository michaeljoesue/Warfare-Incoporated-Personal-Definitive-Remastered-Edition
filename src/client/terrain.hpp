#pragma once
#include <SDL3/SDL.h>
#include <memory>
#include <string_view>
#include <vector>

namespace wi::basin::ui {
// Display only. The world owns the grid even when no terrain pack is present.
class Terrain {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    bool load(std::string_view bytes);
    int templates() const;
    bool draw(SDL_Renderer*,const std::vector<int>& rock,const SDL_FRect& bounds) const;
    Uint32 color(int cell) const;
};
}
