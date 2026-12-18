#pragma once
#include "canvas.hpp"
#include "wi/gait.hpp"
#include <memory>

// The built-in foot soldier of the story missions.
namespace wi::client {
using Texture=std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)>;
Texture infantryAtlas(SDL_Renderer*);
SDL_FRect infantryClip(ux::FootPose);
}
