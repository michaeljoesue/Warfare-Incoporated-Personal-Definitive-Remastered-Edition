#pragma once
#include "wi/copper.hpp"
#include "watch_view.hpp"
#include "ground_view.hpp"
#include <optional>

namespace wi::copper::ui {
constexpr float left=34,top=121,tile=42;
constexpr float mx=84,my=301,mw=554,mh=55,pitch=65;
constexpr float panelX=1110,actionY=405;
inline float x(Cell c) { return left+tile*(c.x+.5f); }
inline float y(Cell c) { return top+tile*(c.y+.5f); }
inline Cell at(float u,float v) {
    if (u<left || v<top || u>=left+tile*cols || v>=top+tile*rows) return off;
    return {int((u-left)/tile),int((v-top)/tile)};
}
enum class Page { home,play,story,missions,custom,setup,options,loading,saving,
                  pause,help,finished,quit,abandon,restart,video,sound,keys,moreKeys,confirm,combat,ridge,inspection };
enum Binding { train,automatic,attack,hold,cancel,selectAll,pause,rateKey,replayKey,saveKey,loadKey,bindCount };
inline constexpr std::array<SDL_Keycode,bindCount> defaults{
    SDLK_T,SDLK_C,SDLK_F,SDLK_S,SDLK_X,SDLK_A,SDLK_SPACE,SDLK_TAB,SDLK_F5,SDLK_F6,SDLK_F9
};
inline constexpr const char* bindNames[]{"TRAIN","AUTO BUILD","ATTACK HQ","HOLD","CANCEL","SELECT ALL",
    "PAUSE","SPEED","REPLAY","SAVE","LOAD"};
std::string keyName(SDL_Keycode key);
inline constexpr int sizes[][2]{{960,600},{1152,720},{1280,800},{1440,900},{1600,1000},{1920,1080}};
struct Prefs {
    int speed=1;
    land::Theme theme=land::Theme::temperate;
    bool contrast=false,bars=true,addKeys=false,bigPointer=false;
    int video=2,repeat=450;
    std::array<SDL_Keycode,bindCount> key=defaults;
    std::array<int,6> gain{75,50,75,50,75,25};
    bool operator==(const Prefs&) const=default;
};
struct Pick {
    SDL_FPoint p{};
    Word serial=0;
};
struct Menu {
    std::array<std::string,8> labels{};
    int size=0;
    void add(std::string s) { labels.at(size++)=std::move(s); }
};
struct Front {
    std::filesystem::path folder;
    Page page=Page::home;
    int focus=0,slot=0;
    std::vector<std::pair<Page,int>> stack;
    Session game;
    std::optional<Session> tape;
    watch::ui::View ridge;
    Prefs prefs;
    GroundView ground;
    static constexpr int previewX=80,previewY=120,zoom=128;
    land::Window area{8,2,10,5};
    Word inspectTick=0;
    bool frozen=false,gridLines=false,example=false;
    std::filesystem::path samplePath;
    void inspectEvent(const SDL_Event& event);
    void drawInspector(SDL_Renderer* renderer);
    std::string terrainLabel() const;
    void cycleTerrain();
    SDL_Window* window=nullptr;
    int pendingMode=2,rebind=-1,lastGroup=-1;
    Uint64 deadline=0,groupAt=0,pulse=0;
    Word highlight=0;
    unsigned audioEpoch=0;
    bool setVideo(int mode);
    void cancelPreview();
    void expire(Uint64 now);
    void bind(SDL_Keycode code);
    void settings(int row);
    void settingsMenu(Menu& m) const;
    std::string hot(int index) const { return keyName(prefs.key[index]); }
    Rule rule=Rule::octile;
    Word seed=1;
    bool running=true,paused=true,backup=false,drag=false,append=false;
    SDL_FPoint mouse{-1,-1},press{};
    std::array<Pick,capacity> shown{};
    std::array<Vehicle,total> previous{};
    Word pressSerial=0,previousTick=limit+1;
    float fraction=1;
    std::array<std::string,3> slots{};
    std::string note;
    Uint64 until=0;
    explicit Front(std::filesystem::path where);
    void tell(std::string text);
    Menu menu() const;
    void visit(Page dest);
    void back();
    void choose(int index);
    void event(const SDL_Event& event);
    void begin();
    void readSlot(int i);
    void writeSlot(int i);
    void preview();
    void storePrefs();
    void action(int which);
    void replay();
    void tick();
    int rate() const;
    void draw(SDL_Renderer* r,SDL_Texture* infantry);
};
#ifdef WI_FRONT_TEST
void smoke(SDL_Renderer*,SDL_Texture*);
#endif
}
