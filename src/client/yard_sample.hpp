#pragma once
#include "surface_light.hpp"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace wi::basin::ui {
// Fractional translation in atlas texels. Floor keeps the footprint
// continuous through zero, including for negative offsets.
struct WeldShift {
    int x,y;
    float weight[4];
    WeldShift(float dx,float dy):x(int(std::floor(dx))),y(int(std::floor(dy))) {
        const float u=dx-x,v=dy-y;
        weight[0]=(1-u)*(1-v); weight[1]=u*(1-v);
        weight[2]=(1-u)*v;     weight[3]=u*v;
    }
    static float blend(float ax,float ay,float bx,float by,float x,float y) {
        const float dx=bx-ax,dy=by-ay,d=dx*dx+dy*dy;
        return d>0 ? std::clamp(((x-ax)*dx+(y-ay)*dy)/d,0.f,1.f) : 0.f;
    }
};
// Opt-in study only. Keep the ordinary materials, simulation and saves independent.
struct YardSample {
    struct Profile {
        Uint64 projectNS=0,shadowNS=0,rasterNS=0,stampNS=0,lightNS=0,updateNS=0,cacheBytes=0;
    } last;
    struct Data;
    inline static std::shared_ptr<Data> data;
    inline static std::array<std::shared_ptr<Data>,3> buildings{};
    static bool expanded();
    static constexpr const char* stage="R5";
    static std::string windowTitle();
    static std::string stationLabel(std::string_view versions);
    struct Cursor { Materials::Frame frame; int actor=0,view=-1,sample=0; Uint64 used=0; };
    std::list<Cursor> slots;
    static void bakeProjections(const std::filesystem::path& folder);
    static const char* coverage() {
        return expanded()?"   4 directions / 3 states":"   0 degrees / normal";
    }
    int view=0; // facing + 4 * health state, zero is the original study
    int site=-1; // -1 retains the original yard; each site owns its own pose cache.
    // Bounds are in one plane's coordinates. A light patch can only change
    // emission. Mechanical coverage can also affect the night cutout.
    struct Changes {
        std::array<SDL_Rect,9> metal{};
        std::array<SDL_Rect,3> emission{},coverage{};
    };
    // A queued SDL draw still owns its source until presentation. A native
    // copy may precede the next batch only after that boundary.
    static inline thread_local Uint64 submitted=0;
    static bool present(SDL_Renderer* renderer) {
        if (!SDL_RenderPresent(renderer)) return false;
        ++submitted;
        return true;
    }
    // A survey can hold several independent poses until the first draw.
    // Keep their material storage alive even when the pose LRU rotates.
    struct Update { Materials::Frame frame; Changes before,now; };
    using Uploads=std::vector<Update>;
    static constexpr std::size_t maxUpdates=6;
    Materials::Frame assembly(int index,int facing,int tier,float fraction,int actor,Uploads* pending);
    int flush(Uploads& pending);
    struct Transfers;
    std::shared_ptr<Transfers> transfers;
    struct Slot {
        Materials::Frame image;
        Changes changes{};
        Uint64 used=0;
        int view=0;
    };
    std::list<Slot> frames;
    static void mount(const std::filesystem::path&);
    void controls(double age,bool powered,float night,int pose,bool inhibit,LightArgs&) const;
    enum class Response { realtime, nearest, continuous, noWeld, coldHeader };
    Materials::Frame frame(int tier,int pose,int fan,Response response,bool solidCasters,bool reference=false,Uploads* pending=nullptr);
};
}
