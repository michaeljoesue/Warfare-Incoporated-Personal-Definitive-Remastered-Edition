#pragma once
#include "relight.hpp"
#include <array>
#include <cstdint>
#include <list>
#include <map>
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
    float gates[32];
    float lamps[34][4];
    float radiance[34][4];
    float shade[16][4]; // 8x8 occupancy projected towards the sun, owned by other structures
};
static_assert(sizeof(LightArgs)==1536);
using Tex7=std::shared_ptr<SDL_Texture>;
struct SurfaceFrame {
    struct Socket { float x,y,z,radius,r,g,b,gain; int group; bool ground=false; };
    struct Circuit {
        int trigger,supply,mask,period,phase;
        std::vector<float> curve;
        bool operator==(const Circuit&) const=default;
    };
    struct Part {
        std::string name;
        int front,clock,fps,count,phase;
    };
    std::vector<Circuit> circuits;
    std::vector<Part> parts;
    std::vector<SDL_FPoint> thresholds,foundation;
    struct Emitter { int type; float x,y,z,dx,dy,dz,gain; };
    std::vector<Emitter> emitters;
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
    using Frame=std::shared_ptr<SurfaceFrame>;
    std::list<Frame> cache;
    std::unordered_set<std::string> unavailable;
    std::map<std::string,std::string> aliases;
    std::size_t bytes=0;
    // One full resolution base, two moving layers and one replacement.
    // Count the CPU atlas, GPU texture and derived masks conservatively.
    static constexpr std::size_t budget=4u*3*16*1024*1024;
    static std::size_t cost(const Frame& f) { return f->atlas.size()*sizeof(SDL_Color)*3; }
    int errors=0,decodes=0;
    std::filesystem::path root;
    std::array<bool,count> mounted{};
    void scan(const std::filesystem::path&);
    Frame get(int kind,int state,const std::string& pose,int tier,int facing,const std::string& part={});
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
