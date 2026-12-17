#pragma once

#include "scene.hpp"
#include <memory>
#include <stdexcept>

namespace wi::client {
inline void require(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}
using Texture = std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)>;
struct Art {
    Texture terrain, rover, font, scout;
    Art(SDL_Renderer* renderer, const Grid& map);
};
Texture infantryAtlas(SDL_Renderer*);
SDL_FRect infantryClip(ux::FootPose);
void draw(SDL_Renderer* renderer, const Art& art, Scene& scene);
} // namespace wi::client
