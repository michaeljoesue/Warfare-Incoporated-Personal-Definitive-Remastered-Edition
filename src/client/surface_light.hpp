#pragma once
#include "relight.hpp"
#include <array>
#include <cstdint>
#include <list>
#include <string>
#include <unordered_set>
namespace wi::basin::ui {
// GPU layout follows relight.hlsl. Positions are relative to the origin of
// the sprite canvas, in game pixels. Z rises above the ground plane.
struct alignas(16) LightArgs {
    Sun sun;
    float sky[4];
    float team[4];
    float layout[4];
    float gates[8];
    float lamps[8][4];
    float radiance[8][4];
};
static_assert(sizeof(LightArgs)==352);
using Tex7=std::shared_ptr<SDL_Texture>;
struct SurfaceFrame {
    struct Socket { float x,y,z,radius,r,g,b,gain; int group; bool ground=false; };
    std::string name;
    int n=0,cols=0,rows=0;
    float span=0,ax=0,ay=0,maxZ=0;
    std::vector<Socket> sockets;
    std::vector<SDL_Color> atlas;
    Tex7 image,silhouette,software;
    bool read(const std::filesystem::path&);
    bool draw(SDL_Renderer*,const SDL_FRect&,const LightArgs&,bool gpu,float opacity);
};
struct Materials {
    std::list<SurfaceFrame> cache;
    std::unordered_set<std::string> unavailable;
    std::size_t bytes=0;
    int errors=0;
    std::filesystem::path root;
    std::array<bool,count> mounted{};
    void scan(const std::filesystem::path&);
    SurfaceFrame* get(int kind,int state,const std::string& pose,int tier);
};
struct Pipeline {
    SDL_GPUDevice* device=nullptr;
    SDL_GPUShader* shader=nullptr;
    SDL_GPURenderState* pass=nullptr;
    explicit Pipeline(SDL_Renderer*);
    ~Pipeline();
    Pipeline(const Pipeline&)=delete;
    Pipeline& operator=(const Pipeline&)=delete;
    bool bind(SDL_Renderer*,const LightArgs&) const;
};
}
