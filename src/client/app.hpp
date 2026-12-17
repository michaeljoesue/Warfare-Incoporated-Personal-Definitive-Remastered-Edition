#pragma once

#include "art.hpp"
#include <filesystem>

namespace wi::client {
void columnSmoke(SDL_Renderer* renderer,const Scene& base,const Art& art,bool restart);
void infantrySmoke(SDL_Renderer* renderer,const Scene& base,const Art& art,bool restart);
int resumeSmoke(SDL_Renderer* renderer, Scene& scene, const Art& art);
int squadSmoke(SDL_Renderer* renderer, Scene& scene, const Art& art);
int smoke(SDL_Renderer* renderer, Scene& scene, const Art& art);
void play(SDL_Window* window, SDL_Renderer* renderer, Scene& scene, Art& art,
          const std::filesystem::path& directory, unsigned frameLimit = 0);
} // namespace wi::client
