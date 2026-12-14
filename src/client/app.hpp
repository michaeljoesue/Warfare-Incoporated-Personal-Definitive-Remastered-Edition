#pragma once

#include "art.hpp"
#include <filesystem>

namespace wi::client {
int smoke(SDL_Renderer* renderer, Scene& scene, const Art& art);
void play(SDL_Window* window, SDL_Renderer* renderer, Scene& scene, Art& art,
          const std::filesystem::path& directory, unsigned frameLimit = 0);
} // namespace wi::client
