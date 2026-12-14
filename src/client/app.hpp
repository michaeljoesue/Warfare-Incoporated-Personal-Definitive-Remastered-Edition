#pragma once

#include "art.hpp"
#include <filesystem>

namespace wi::client {
int resumeSmoke(SDL_Renderer* renderer, Scene& scene, const Art& art);
int squadSmoke(SDL_Renderer* renderer, Scene& scene, const Art& art);
int smoke(SDL_Renderer* renderer, Scene& scene, const Art& art);
void play(SDL_Window* window, SDL_Renderer* renderer, Scene& scene, Art& art,
          const std::filesystem::path& directory, unsigned frameLimit = 0);
} // namespace wi::client
