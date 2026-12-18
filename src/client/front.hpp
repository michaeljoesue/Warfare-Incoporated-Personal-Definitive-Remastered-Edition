#pragma once
#include "basin_view.hpp"
#include <array>
#include <utility>

// The menus around the Sandbox, and the settings kept between sessions.
namespace wi::ui {
constexpr float mx=84,my=301,mw=554,mh=55,pitch=65;
enum class Page { home,options,video,confirm,sound,keys,moreKeys,quit,sandbox };
enum Binding { repeatKey,loopKey,attack,hold,cancel,selectAll,pause,rateKey,replayKey,saveKey,loadKey,bindCount };
inline constexpr std::array<SDL_Keycode,bindCount> defaults{
    SDLK_T,SDLK_C,SDLK_F,SDLK_S,SDLK_X,SDLK_A,SDLK_SPACE,SDLK_TAB,SDLK_F5,SDLK_F6,SDLK_F9
};
inline constexpr const char* bindNames[]{"BUILD SAME AGAIN","LOOP PRODUCTION","ATTACK MOVE","STOP","CANCEL JOB",
    "SELECT ALL","PAUSE","SPEED","REPLAY","SAVE","LOAD"};
std::string keyName(SDL_Keycode key);
inline constexpr int sizes[][2]{{960,600},{1152,720},{1280,800},{1440,900},{1600,1000},{1920,1080}};
struct Prefs {
    int speed=1,video=2;
    std::array<SDL_Keycode,bindCount> key=defaults;
    std::array<int,6> gain{75,50,75,50,75,25};
    bool operator==(const Prefs&) const=default;
};
struct Front {
    std::filesystem::path folder;
    Page page=Page::home;
    int focus=0;
    std::vector<std::pair<Page,int>> stack;
    std::unique_ptr<basin::ui::View> field;
    Prefs prefs;
    SDL_Window* window=nullptr;
    int pendingMode=2,rebind=-1;
    Uint64 deadline=0,until=0;
    bool running=true;
    // Part of the current 60 Hz tick that has passed.
    float fraction=1;
    std::string note;
    explicit Front(std::filesystem::path where);
    std::vector<std::string> menu() const;
    std::string hot(int index) const { return keyName(prefs.key[index]); }
    void tell(std::string text);
    void visit(Page dest);
    void back();
    void choose(int index);
    void play(bool saved);
    void settings(int row);
    void storePrefs();
    bool setVideo(int mode);
    void cancelPreview();
    void expire(Uint64 now);
    void bind(SDL_Keycode code);
    void event(const SDL_Event& event);
    void tick(int pulses=5) { if (field) field->tick(pulses); }
    bool consumeTime(Uint64& debt);
    int rate() const { return page==Page::sandbox?field->rate():0; }
    void draw(SDL_Renderer* r);
};
#ifdef WI_FRONT_TEST
void smoke(SDL_Renderer*);
void reviewField(SDL_Renderer*,const basin::ui::Art&);
#endif
}
