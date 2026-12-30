#pragma once
#include "daylight.hpp"
#include "render_settings.hpp"
#include <deque>
#include <filesystem>
#include <functional>

namespace wi::basin::ui {
struct View;
// WI-FRONT-7 persists these numbers. Slot zero migrates to dynamic.
enum class LightMode { dynamic=1, shadows=2 };
constexpr LightMode nextLighting(LightMode m) {
    return m==LightMode::dynamic?LightMode::shadows:LightMode::dynamic;
}
inline const char* modeLabel(LightMode m) {
    return m==LightMode::shadows?"DYNAMIC + SHADOWS":"DYNAMIC";
}
// Render-only state. No resources, sounds or extra commands in a replay.
struct TrackMark {
    float x,y,dx,dy;
    int tick;
    unsigned viewers;
    bool crater;
};
struct Beam {
    float x,y,z,radius;
    float r,g,b,gain;
    float dx=0,dy=0;
};
SDL_Renderer* fieldRenderer(SDL_Window*,bool software);
// A launch-only comparison. Never persisted in a replay, save or preferences.
enum class YardStudy { disabled, realtime, hybrid };
struct Relight {
    inline static SunPath sunPath=SunPath::original;
    inline static bool integratedCircuits=false;
    inline static bool specialists=false; // Four locked samples, opt-in only.
    inline static bool yardB=false; // Mount a pinned specimen for either study.
    inline static const char* yardVersion="unloaded";
    inline static const char* stationVersions="unloaded";
    inline static bool yardC=false; // Continuous hybrid response.
    inline static YardStudy yardStudy=YardStudy::disabled;
    // Isolated comparison controls, never stored in the world or a replay.
    struct YardProbe {
        bool oldFilter=false,omitStalled=false,nearest=false,oldShadow=false,omitLens=false;
        unsigned circuits=31;
    } yardProbe;
    struct Scene;
    std::shared_ptr<Scene> scene;
    RenderOptions options;
    LightMode mode=LightMode::dynamic;
    std::deque<TrackMark> marks;
    void advance(const World&);
    void discardTimeline();
    void prepare(SDL_Renderer*,const std::filesystem::path& audio);
    void begin(SDL_Renderer*,const View&,const DayLighting&);
    void ground(SDL_Renderer*,const View&) const;
    void sparks(SDL_Renderer*,const View&) const;
    void spill(SDL_Renderer*,const View&) const;
    bool object(SDL_Renderer*,const View&,const Actor&,float x,float y,bool preview=false,
                const std::function<void()>& crossing={}) const;
    // Rendering only: an ordinary moving actor may cross multiple surfaces.
    bool mapped(int id) const;
    bool depthDoor(const Actor&) const;
    bool unit(SDL_Renderer*,const View&,const Actor&,const std::function<bool()>& draw) const;
    struct Counts {
        int assemblyPoses=0;
        int sites=0,contacts=0,shade=0,particles=0,clipped=0,decodes=0,casters=0,prefetched=0,intervals=0,bounces=0,blends=0;
        // Subcounts identify accepted SITE emitters and directed socket fallbacks.
        int arcs=0,explicitArcs=0,steered=0,reusedRays=0;
        int viewMask[4]{},tierMask[4]{},previewFacing=-1;
        int studyYards=0,studyHalos=0,vents=0,rotor=-1,work=-1,previewKind=-1;
        float beacon=0,entrance=0;
        int station[3]{},turbine=-1,infantryDoor=-1,vehicleDoor=-1,factoryFan=-1,exhaust=0;
        float warning=0,pilot=0,reader=0,room=0,sill=0,headerA=0,headerB=0;
        float roof=0,jamb=0,feet=0;
        int liveSparks=0,damageTails=0;
        Uint64 decodeNS=0,uploadNS=0,castNS=0,particleNS=0,poseNS=0;
        int grouped=0;
        Uint64 groupNS=0;
        Uint64 siteNS[3]{},siteRefresh[3]{},siteBytes[3]{};
        int ambientCrossings=0,pools=0,neighbors=0,litUnits=0,plants=0,litPlants=0,blocked=0;
        Uint64 projectNS=0,proxyNS=0,rasterNS=0,stampNS=0,localNS=0,updateNS=0,stampBytes=0;
    };
    Counts counts() const;
    bool gpu() const;
    int surfaces() const;
    int rejected() const;
    bool painted(int id) const;
    Actor::Spot display(const Actor&,int ticks,double fraction) const;
    bool terrain(SDL_Renderer*,const View&,bool begin) const;
};
}
