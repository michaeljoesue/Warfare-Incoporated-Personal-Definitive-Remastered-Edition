#pragma once
#include "wi/landscape.hpp"
#include <SDL3/SDL.h>
#include <memory>

namespace wi::copper::ui {
class GroundView {
    using Texture=std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)>;
    struct Pass {
        std::map<land::Key,land::Clip> base,overlays;
        Texture texture{nullptr,SDL_DestroyTexture};
    };
    land::Layout layout;
    std::vector<land::Placement> cells;
    Pass pass;
    land::Window shown{};
    std::vector<land::Placement> clipped;
    SDL_Renderer* owner=nullptr;
    int current=-1;
    bool fallback=false;
    Pass build(SDL_Renderer* r,land::Theme theme,const std::filesystem::path& directory,bool local);
public:
    GroundView();
    void reset();
    void draw(SDL_Renderer* r,const std::filesystem::path& root,land::Theme theme,
              std::uint32_t tick,float x,float y,float scale,land::Window area,
              const std::filesystem::path* preview=nullptr);
    land::Key keyAt(int x,int y) const { return layout.at(x,y); }
    bool failed() const { return fallback; }
    std::size_t overrides() const { return pass.overlays.size(); }
    const char* status() const {
        return fallback?"PACK ERROR  /  BUILT-IN":overrides()?"LOCAL TILE PACK":"BUILT-IN TERRAIN";
    }
};
}
