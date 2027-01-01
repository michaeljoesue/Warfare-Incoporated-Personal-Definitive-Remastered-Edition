#pragma once
#include "relight.hpp"
#include <array>
#include <cstdint>
#include <list>
#include <fstream>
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
    float shade[64][4]; // 16x16 attenuation, or 32x32 packed coverage (team.w == 2)
    float attenuation(int x,int y) const {
        if (team[3]<1.5f) return shade[y*4+x/4][x%4];
        const auto lane=unsigned(shade[y*2+x/16][(x/4)%4]);
        return .65f*float((lane>>(6*(x%4)))&63u)/63;
    }
    float micro[9][4]; // positive = projected lens, negative = local diffuse return
    float bounce[4];
    float lod[4]; // lower tier side, high tier weight, display pixel footprint, gate per texel
    float crop[4]; // upper atlas window, in canvas texels
    // Zero-initialization preserves every response for existing callers.
    float coarse[4];
    float omit[4]; // normals, roughness, specular, material AO
    float grade[4]; // emission off, sky off, exposure delta, desaturation
    float water[4]; // relief off, flow off, landscape off, reserved
    float direct[4]; // directional tint, horizontal diffuse sky
    Sun moon;
    float lunar[4];
};
static_assert(sizeof(LightArgs)==2608);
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
    SDL_Rect rect{};
    SDL_FRect window(const SDL_FRect& dst) const {
        return {dst.x+rect.x*dst.w/n,dst.y+rect.y*dst.h/n,rect.w*dst.w/n,rect.h*dst.h/n};
    }
    std::vector<SDL_Color> atlas;
    Tex7 image,silhouette,software,pair;
    struct LitRows;
    bool recycledShell=false,refreshProjection=false;
    std::string mate;
    std::size_t pairBytes=0;
    struct Caster { Uint8 low,high; };
    std::vector<Caster> columns;
    struct Interval { Uint16 x,y,low,high; };
    std::vector<Interval> moving;
    std::array<float,3> nozzle{};
    float shiftX=0,shiftY=0;
    bool read(const std::filesystem::path&);
    bool parse(std::istream&,std::uintmax_t,bool bank);
    bool prepare(SDL_Renderer*,bool gpu);
    bool draw(SDL_Renderer*,const SDL_FRect&,const LightArgs&,bool gpu,float opacity,const SurfaceFrame* lower=nullptr,
              std::shared_ptr<LitRows>* history=nullptr);
};
struct Materials {
    using Frame=std::shared_ptr<SurfaceFrame>;
    std::list<Frame> cache;
    std::unordered_set<std::string> unavailable;
    std::map<std::string,std::string> aliases;
    struct Bank {
        struct Range { std::int64_t offset; int length; };
        std::map<std::string,Range> ranges;
        std::ifstream file;
        bool load(const std::filesystem::path&,const std::string&,std::map<std::string,std::string>&);
        bool read(const std::string&,SurfaceFrame&);
    };
    std::map<int,Bank> banks;
    std::size_t bytes=0;
    // Reserve both atlases plus a quarter each for the mask and software
    // buffer. Only charge a paired texture when it actually exists: three
    // 1024-square layers must fit together at single-tier zoom.
    static constexpr std::size_t budget=4u*3*16*1024*1024;
    static std::size_t cost(const Frame& f) { return 4096+f->atlas.size()*sizeof(SDL_Color)*5/2+f->pairBytes+
        f->moving.size()*sizeof(SurfaceFrame::Interval)+f->columns.size()*sizeof(SurfaceFrame::Caster); }
    void accountPair(const Frame& frame,std::size_t oldSize);
    int errors=0,decodes=0;
    Uint64 decodeNS=0;
    std::filesystem::path root;
    std::array<bool,count> mounted{};
    // Optional runtime sequences per facing and damage state. Each pose is
    // a full relight surface; the simulation is independent of sample count.
    struct Clip { int frames=0,sale=0; };
    std::map<std::string,Clip> clips;
    Frame assembly(int kind,int facing,int tier,bool sale,float builtFraction);
    void scan(const std::filesystem::path&);
    Frame get(int kind,int state,const std::string& pose,int tier,int facing,const std::string& part={});
};
struct Pipeline {
    SDL_GPUDevice* device=nullptr;
    SDL_GPUShader* shader=nullptr;
    SDL_GPURenderState* pass=nullptr;
    static std::shared_ptr<Pipeline> acquire(SDL_Renderer*);
    explicit Pipeline(SDL_Renderer*);
    ~Pipeline();
    Pipeline(const Pipeline&)=delete;
    Pipeline& operator=(const Pipeline&)=delete;
    bool bind(SDL_Renderer*,const LightArgs&) const;
};
}
