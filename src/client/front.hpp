#pragma once
#include "wi/copper.hpp"
#include "watch_view.hpp"
#include <optional>

namespace wi::copper::ui {
constexpr float left=34,top=121,tile=42;
constexpr float mx=84,my=307,mw=554,mh=58,pitch=69;
constexpr float panelX=1110,actionY=405;
inline float x(Cell c) { return left+tile*(c.x+.5f); }
inline float y(Cell c) { return top+tile*(c.y+.5f); }
inline Cell at(float u,float v) {
    if (u<left || v<top || u>=left+tile*cols || v>=top+tile*rows) return off;
    return {int((u-left)/tile),int((v-top)/tile)};
}
enum class Page { home,play,story,missions,custom,setup,options,loading,saving,
                  pause,help,finished,quit,abandon,restart,combat,ridge };
struct Prefs {
    int speed=1;
    bool contrast=false,bars=true,alternate=false,addKeys=false;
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
    Rule rule=Rule::octile;
    Word seed=1;
    bool running=true,paused=true,backup=false,drag=false,append=false;
    SDL_FPoint mouse{-1,-1},press{};
    std::array<Pick,capacity> shown{};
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
