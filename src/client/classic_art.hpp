#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <filesystem>
#include <memory>
#include <string>

namespace wi::copper::ui {
// Optional read-only artwork. No path or pixel enters the simulation.
class ClassicArt {
    struct Frame {
        std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> image{nullptr,SDL_DestroyTexture};
        int x=0,y=0,w=0,h=0,hold=0;
    };
    std::array<Frame,73> frames{};
    SDL_Renderer* renderer=nullptr;
    bool attempted=false,invalid=false;
    void read(const std::filesystem::path& dir,const std::string& name);
    void blit(int index,float x,float y,float size,bool east,bool center=false) const;
public:
    bool enabled=true;
    bool ready() const { return bool(renderer); }
    bool active() const { return enabled && ready(); }
    const char* status() const {
        return !enabled?"OFF":ready()?"73 FRAMES":invalid?"CHECK FILES":"NOT LINKED";
    }
    void ensure(SDL_Renderer* r,const std::filesystem::path& preferences);
    void reset();
    void headquarters(float x,float y,bool east,int hp,int maximum,Uint32 tick) const;
    void tank(float x,float y,float yaw,float dx,float dy,bool east,int flash) const;
};
}
