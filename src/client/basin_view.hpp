#pragma once
#include "wi/match.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <algorithm>
#include <vector>
#include <map>
#include "hd_library.hpp"
#include "terrain.hpp"
#include "daylight.hpp"
#include "relight.hpp"
#include "yard.hpp"
#include "barracks.hpp"
#include <array>
namespace wi::ui {
enum Binding { repeatKey,loopKey,attack,hold,cancel,selectAll,pause,rateKey,replayKey,saveKey,loadKey,barsKey,bindCount };
inline constexpr std::array<SDL_Keycode,bindCount> defaults{
    SDLK_T,SDLK_C,SDLK_F,SDLK_S,SDLK_X,SDLK_A,SDLK_SPACE,SDLK_TAB,SDLK_F5,SDLK_F6,SDLK_F9,SDLK_V
};
std::string keyName(SDL_Keycode key);
}
namespace wi::basin::ui {
// The layout is made for 1440 by 900 units and grows with the window. The map
// takes whatever the frame leaves, the panel keeps to the right edge.
constexpr int tile=32,designW=1440,designH=900;
constexpr float ox=24,oy=92;
// The progress strip belongs on the edge opposite the exit, including
// while the next order is at zero and the paid unit still crosses the sill.
struct FactoryStrips { float health,training; };
inline FactoryStrips factoryStrips(const Actor& a) {
    const float bottom=a.def().h*float(tile);
    if (a.facing<0) return {-3.f,a.kind==hrc?3.f:bottom-5.f};
    // Both infantry pads occupy the same half of the rotated footprint.
    const bool rear=a.facing>=2;
    return rear?FactoryStrips{bottom-2.f,bottom-8.f}:FactoryStrips{-3.f,3.f};
}
// The READY ring stays on the release cell. Its text must clear both
// the ring and the vehicle's interpolated health strip during dispatch.
inline constexpr float crossingHealth=-10.f;
inline float readyTextY(float pad,float vehicle,float age,float top) {
    const float above=pad-31.f-age;
    const float clear=vehicle-16.f+crossingHealth-8.f-3.f;
    const float y=above<clear?above:clear;
    if (y>=top) return y;
    const float below=pad+21.f+age*.7f;
    return below>vehicle+21.f?below:vehicle+21.f;
}
// At the north edge the vertical fallback points back into the roof.
// Keep the whole five-character caption outside the near side of the
// factory whenever that side is on screen. Do not move the release ring.
inline float readyTextX(float pad,bool below,float bayLeft,float bayRight,float left,float right) {
    constexpr float text=40.f,margin=5.f;
    float x=pad-12;
    if (below && x<bayRight+margin && x+text>bayLeft-margin) {
        const float west=bayLeft-margin-text,east=bayRight+margin;
        const bool nearWest=pad<(bayLeft+bayRight)*.5f;
        if (west>=left && (nearWest || east+text>right)) x=west;
        else if (east+text<=right) x=east;
    }
    return std::clamp(x,left,std::max(left,right-text));
}
constexpr int panel=1072,miniX=1081,miniY=448,miniScale=2;
inline constexpr const char* fieldTabs[]{"BUILD","TRAIN","SPAWN","TOOLS"};
constexpr int fieldTabCount=int(std::size(fieldTabs)),fieldTabWidth=344/fieldTabCount;
// For a point in panel coordinates, which are those of a 1440 wide window.
inline int mapCell(float x,float y) {
    return x<miniX || y<miniY?-1:cell(int(x-miniX)/miniScale,int(y-miniY)/miniScale);
}
inline constexpr Uint32 factionColor[]{0x63e4c6,0xff8172,0xffcf48,0xc88bff,
    palette[0],palette[1],palette[2],palette[3],palette[4],palette[5],palette[6],palette[7]};
// Simulation progress is shared by the material, shadow and fallback passes.
// Old saves and replay revisions 1-7 retain their original visual-only cue.
inline float placement(const World& w,const Actor& a,float subTick) {
    if (a.transition) {
        const float t=std::clamp((float(w.ticks-a.transitionStart())+subTick)/a.transitionTicks(),0.f,1.f);
        return a.selling()?1.f-t:t;
    }
    for (const auto& e:w.effects) if (e.damage==placed && e.start==a.born && e.kind==a.kind && e.origin==a.pos && e.side==a.side)
        return std::clamp((float(w.ticks-e.start)+subTick)/float(e.end-e.start),0.f,1.f);
    return 1;
}
// A building's own recording for Select, Damaged, Destroyed, Repair or
// AbortRepair, named as in the original sound list. Empty means the original
// is silent: walls when selected or damaged.
inline std::string structureSound(int k,std::string_view cue) {
    const char* owner=k==hq?"Headquarters":k==hrc?"HumanResourceCenter":k==processor?"GalaxiteProcessor":
        k==generator?"Reactor":
        k==vts?"VehicleTransportStation":k==warehouse?"GalaxiteWarehouse":
        k==gatling || k==wall?"MachineGunTower":k==rocket?"RocketTower":nullptr;
    if (!owner || (k==wall && (cue=="Select" || cue=="Damaged"))) return {};
    return std::string(owner)+std::string(cue);
}
enum Visual { sparks=count+8,missile,burst,blast,dust,targetRing,slug,shell,plume,symbol };
struct Art {
    struct Region {
        std::shared_ptr<SDL_Texture> texture;
        SDL_FRect src{};
        std::shared_ptr<const std::vector<SDL_Color>> native{};
        explicit operator bool() const { return bool(texture); }
    };
    struct Layer {
        Region image;
        std::array<Region,liveries> colors{};
        int x=0,y=0,w=0,h=0;
    };
    struct Frame {
        Region image;
        std::array<Region,liveries> colors{};
        int x=0,y=0,w=0,h=0,hold=1;
        float zoom=1;
        SDL_FPoint mount{};
        bool blank=false;
        std::vector<Layer> overlays;
    };
    std::map<int,std::vector<Frame>> strips;
    int loaded=0,missing=0,types=0,blanks=0,documents=0,frames=0,images=0,rejected=0;
    std::string firstProblem;
    void problem(const std::string& item,bool corrupt=false) {
        if (corrupt) ++rejected; else ++missing;
        if (firstProblem.empty()) firstProblem=item;
    }
    void unreadable(const std::filesystem::path& dir,const std::string& name) {
        std::error_code ec;
        problem(name,std::filesystem::exists(dir/name,ec));
    }
    int badFiles() const { return missing+rejected+hd.broken; }
    std::filesystem::path audio,cues;
    // Strip numbers by document and original strip name.
    std::map<int,std::map<std::string,int>> named;
    mutable HdLibrary hd;
    BarracksArt barracks;
    mutable std::vector<NightMask> nightMasks;
    float darkness=0;
    bool shortage[maxSides]{};
    bool sharp=true;
    // Set per object while drawing. beat is the part of the current update.
    mutable float beat=0;
    mutable bool harmed=false,closing=false,glow=false;
    int length(int kind,int strip) const;
    SDL_FPoint mount(int kind,int strip,int frame=0) const;
    // Offset of the barrel from the middle of a unit's or tower's cell.
    SDL_FPoint muzzle(int kind,float dx,float dy) const;
    bool has(int kind,int strip) const { return strips.contains(kind*64+strip); }
    static constexpr bool temporaryPortrait(int k) {
        return k==generator || k==hq || k==hrc;
    }
    bool portrait(SDL_Renderer*,int kind,float x,float y,int side) const;
    bool once(SDL_Renderer*,int kind,int strip,float x,float y,int side,int age,bool keep=false) const;
    void sequences(SDL_Renderer*,const std::filesystem::path&);
    bool completeSequences() const;
    bool tried=false;
    void load(SDL_Renderer* r);
    void loadFrom(SDL_Renderer* r,const std::filesystem::path& dir);
    bool draw(SDL_Renderer* r,const Actor& a,const World& w,float x,float y) const;
    bool show(SDL_Renderer* r,int k,int strip,int frame,float x,float y,int side,
              bool icon=false,int clock=-1) const;
};
enum Tool { addOre=count+2,addRock,eraseTile,damage,grant,clearMoney,grow,baseMap,readyMap,blankMap,unfold,
            waterBrush,bridgeBrush,roadBrush,priorMap,nextMap,openMap,saveMap };
// progress: the yard's share of the building in hand, or -1. held: the
// building waits on hold.
struct Item { int k; std::string title,detail; float progress=-1; bool held=false; };
// What the player looks at: the map pixel in the upper left corner, and how
// many layout units one map pixel takes.
struct Camera { float x=0,y=0,zoom=1; };
struct Screen { float w=designW,h=designH,density=1; };
std::string saveReadError(const std::filesystem::path&,const char* missing);
struct ReplayEntry {
    std::filesystem::path file;
    std::string title,date,detail,start;
};
std::vector<ReplayEntry> listReplays(const std::filesystem::path& folder);
struct View {
    std::array<SDL_Keycode,wi::ui::bindCount> bindings=wi::ui::defaults;
    std::string hint(wi::ui::Binding action) const { return wi::ui::keyName(bindings[action]); }
    Match match;
    World& world=match.world;
    Camera cam;
    Screen screen;
    bool scrolling=false,grabbing=false;
    float mapW() const { return screen.w-(designW-panel)-2*ox; }
    float mapH() const { return screen.h-oy-104; }
    float shift() const { return screen.w-designW; }
    // Natural size is as far out as it goes.
    static constexpr float leastZoom=1,mostZoom=3;
    // Map positions and input use one raster grid. Recorded commands carry
    // the density of their original grid, independent of the viewer's DPI.
    bool recordedGrid=false;
    float gridDensity() const {
        return Relight::specialists && !recordedGrid?std::min(16.f,16.f*screen.density):screen.density;
    }
    float scale() const;
    // Where the map's upper left corner falls, in map pixels.
    SDL_FPoint base() const;
    SDL_FPoint toMap(float u,float v) const { return {u/scale(),v/scale()}; }
    SDL_FPoint toScreen(SDL_FPoint p) const { return {p.x*scale(),p.y*scale()}; }
    float px(int p) const { return base().x+tile*col(p); }
    float py(int p) const { return base().y+tile*row(p); }
    void fit(Screen to);
    void aim(float mx,float my);
    void clampView();
    void zoomAt(float u,float v,float steps);
    // Looking around never touches the game, so it is not recorded.
    bool look(const SDL_Event& e);
    void glide(float seconds);
    int locate(float u,float v) const;
    int pick(float u,float v) const;
    void center(int p);
    void home();
    void step();
    // Offset into the already reserved update, used for both picking
    // and rendering. Neither input nor rendering advances the world.
    float subTick=0;
    void present(float fraction);
    SDL_FPoint point(const Actor& a) const;
    SDL_FPoint radarPoint(const Actor& a) const {
        const auto p=lighting7.display(a,world.ticks,subTick);
        constexpr float ratio=float(miniScale)/tile;
        return {miniX+float(p.x)*ratio,miniY+float(p.y)*ratio};
    }
    Art art;
    Lighting lighting;
    Relight lighting7;
    Terrain ground;
    // Local inspection tools. Never part of a match command or a replay.
    bool soilLamp=false;
    int soilChannel=0;
    Biome biome=Biome::grass;
    std::filesystem::path folder;
    int mapSlot=0;
    std::filesystem::path droppedMap;
    std::string mapName() const;
    void mapAction(int action);
    std::vector<int> selected;
    std::array<std::array<std::vector<int>,10>,maxSides> groups;
    // Playback uses a private view and the same input interpreter. It
    // cannot write slots, restart the live field or advance its clock.
    struct Input { int time; SDL_Event event; SDL_Keymod modifiers; float subTick; Camera cam; Screen screen; };
    std::vector<Input> tape;
    std::unique_ptr<View> playback;
    // V1 has no simulation revision. Probe an isolated copy in short slices
    // before exposing a timeline, then pin its rules for every seek.
    bool unversioned=false;
    Rules rules=currentRules;
    std::unique_ptr<View> probe;
    void startProbe(Rules candidate);
    void pumpProbe();
    void replayInputs(View& copy,std::size_t& index) const;
    std::unique_ptr<Match> anchor;
    std::size_t cursor=0;
    std::vector<int> initialSelection;
    int initialSide=0;
    bool replayOk=false,overflow=false;
    void recordFromHere();
    static constexpr std::size_t replayLimit=262144;
    // The owner keeps the live game or an archive's reference endpoint.
    // Only the child executes recorded commands. Its anchor is always null.
    bool spectator=false,fromFile=false,replayPaused=false,fullVision=false,scrubbing=false;
    int replaySpeed=1,viewSide=-1,seekGoal=-1,livePhase=0;
    bool autoSaved=false;
    std::vector<std::unique_ptr<View>> checkpoints;
    bool beginReplay();
    void endReplay(bool complete);
    void replayTick();
    void replayInput(const SDL_Event& e);
    void jumpTo(int tick);
    void pumpSeek();
    void replayOverlay(SDL_Renderer* r) const;
    bool saveReplay() const;
    bool loadReplay(const std::filesystem::path& path);
    int watching() const { return viewSide<0?playback->side:viewSide; }
    bool hasReplay() const { return !overflow && anchor && world.ticks>anchor->world.ticks; }
    static void copyPosition(const View& src,View& dest);
    void process(const SDL_Event& e,SDL_Keymod modifiers);
    // What the menus around it have to do next.
    enum Wish { none,leaveField,openMenu,quickSave,quickLoad,quickBackup };
    Wish wish=none;
    bool paused=true,drag=false,brush=false,assault=false,help=false,leave=false,showArt=true;
    bool report=false;
    int directive=0;
    int rotation=0;
    float wheelRemainder=0; // Live device input. Replays store only whole quarter turns.
    bool placingBuilding() const { return tool==unfold || (tool>=hrc && tool<count); }
    int placementFacing() const {
        return rules>=Rules::facings && (tool==unfold || rotatable(tool))?rotation:-1;
    }
    int pressed=0,side=0,tab=0,page=0,speed=1,phase=0,tool=-1,preset=1,confirm=0;
    float x=-1,y=-1,startX=0,startY=0;
    std::string message;
    Uint64 until=0;
    // Original sound names waiting for the mixer, and the last place that
    // was attacked. Neither belongs to the simulation.
    mutable std::vector<std::string> voices;
    struct Alert { int cell=-1,tick=0; };
    std::array<Alert,maxSides> alerts{};
    // The object an order was just aimed at lights up for a moment.
    int struck=0; Uint64 struckUntil=0;
    void say(std::string name) { if (voices.size()<8) voices.push_back(std::move(name)); }
    void respond(const Actor& a,const char* what);
    void watch();
    explicit View(const std::filesystem::path& where):folder(where) {}
    Actor* focus();
    std::vector<Item> items();
    void clearTool();
    void choose(int k);
    void reset(int layout);
    void begin(const Setup& setup) { adopt(Match::begin(setup)); }
    void adopt(Match next);
    std::string sandboxReadError(bool backup) const;
    bool restore(bool backup);
    void tell(std::string msg);
    enum Command { stopOrder,advanceOrder,repairOrder,sellOrder,cancelOrder,fireMode,
                   saveOrder,loadOrder,swapSide,guide,loadBackup,mineOrder,deployOrder };
    bool reviewing() const { return !match.free() && world.result!=0; }
    bool canCommand(Command which,const Actor* a) const;
    Command primary(const Actor* a) const;
    void command(Command which);
    void apply(int p);
    void target(int p,bool more);
    void event(const SDL_Event& e);
    void tick(int pulses=5);
    void draw(SDL_Renderer* r,bool alwaysBars=true);
    int rate() const { return playback?(probe || replayPaused || seekGoal>=0 || scrubbing?0:replaySpeed):reviewing() || paused || report || help || leave || confirm?0:speed; }
};
}
