#pragma once
#include "wi/basin.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <vector>
#include <map>
#include "hd_library.hpp"
namespace wi::basin::ui {
constexpr int ox=24,oy=92,tile=32,panel=1072;
constexpr int across=32,downMap=22,miniX=1081,miniY=448,miniScale=2;
inline int mapCell(float x,float y) {
    return x<miniX || y<miniY?-1:cell(int(x-miniX)/miniScale,int(y-miniY)/miniScale);
}
enum Visual { sparks=count+8,missile,burst,blast,dust,targetRing,slug,shell,plume,badge,padLight,symbol,tracer };
struct Art {
    struct Layer {
        std::shared_ptr<SDL_Texture> image,opposing,site,shade;
        int x=0,y=0,w=0,h=0;
    };
    struct Frame {
        std::shared_ptr<SDL_Texture> image,opposing,site,shade;
        int x=0,y=0,w=0,h=0,hold=1;
        float zoom=1;
        SDL_FPoint mount{};
        bool blank=false;
        std::vector<Layer> overlays;
    };
    std::map<int,std::vector<Frame>> strips;
    int loaded=0,missing=0,types=0,blanks=0,documents=0,frames=0,images=0,rejected=0;
    std::filesystem::path audio,cues;
    // Strip numbers by document and original strip name.
    std::map<int,std::map<std::string,int>> named;
    mutable HdLibrary hd;
    bool sharp=true;
    // Set per object while drawing. beat is the part of the current update.
    mutable float beat=0;
    mutable bool harmed=false,closing=false,glow=false;
    int length(int kind,int strip) const;
    SDL_FPoint mount(int kind,int strip,int frame=0) const;
    // Offset of the barrel from the middle of a unit's or tower's cell.
    SDL_FPoint muzzle(int kind,float dx,float dy) const;
    bool has(int kind,int strip) const { return strips.contains(kind*64+strip); }
    bool portrait(SDL_Renderer*,int kind,float x,float y,int side) const;
    bool once(SDL_Renderer*,int kind,int strip,float x,float y,int side,int age,bool keep=false) const;
    void sequences(SDL_Renderer*,const std::filesystem::path&);
    bool tried=false;
    void load(SDL_Renderer* r,const std::filesystem::path& folder);
    bool draw(SDL_Renderer* r,const Actor& a,const World& w,float x,float y) const;
    bool show(SDL_Renderer* r,int k,int strip,int frame,float x,float y,int side,
              bool icon=false,int clock=-1) const;
};
enum Tool { addOre=count+2,addRock,eraseTile,damage,grant,clearMoney,grow,baseMap,readyMap,blankMap,unfold };
struct Item { int k; std::string title,detail; };
struct View {
    World world=World::start(1);
    int leftCol=0,topRow=0;
    bool scrolling=false;
    int px(int p) const { return ox+tile*(col(p)-leftCol); }
    int py(int p) const { return oy+tile*(row(p)-topRow); }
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
    Art art;
    std::filesystem::path folder;
    std::vector<int> selected;
    std::array<std::array<std::vector<int>,10>,2> groups;
    // Playback uses a private view and the same input interpreter. It
    // cannot write slots, restart the live field or advance its clock.
    struct Input { int time; SDL_Event event; SDL_Keymod modifiers; float subTick; };
    std::vector<Input> tape;
    std::unique_ptr<View> playback;
    std::unique_ptr<World> anchor;
    std::size_t cursor=0;
    std::vector<int> initialSelection;
    int initialSide=0,initialLeft=0,initialTop=0;
    bool replayOk=false,overflow=false;
    void recordFromHere();
    void replayTick();
    void process(const SDL_Event& e,SDL_Keymod modifiers);
    bool exitRequested=false;
    bool paused=true,drag=false,brush=false,assault=false,help=false,leave=false,showArt=true;
    bool report=false;
    int directive=0;
    int pressed=0,side=0,tab=0,page=0,speed=1,phase=0,tool=-1,preset=1,confirm=0;
    float x=-1,y=-1,startX=0,startY=0;
    std::string message;
    Uint64 until=0;
    // Original sound names waiting for the mixer, and the last place that
    // was attacked. Neither belongs to the simulation.
    mutable std::vector<std::string> voices;
    int trouble=-1,troubleTick=-100000;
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
    bool restore(bool backup);
    void tell(std::string msg);
    void command(int which);
    void apply(int p);
    void target(int p,bool more);
    void event(const SDL_Event& e);
    void tick(int pulses=5);
    void draw(SDL_Renderer* r);
    int rate() const { return playback?speed:paused || report || help || leave || confirm?0:speed; }
};
}
