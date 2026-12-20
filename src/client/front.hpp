#pragma once
#include "basin_view.hpp"
#include <array>
#include <iterator>
#include <utility>

// The menus around the game, its save slots, and the settings kept between
// sessions.
namespace wi::ui {
using basin::Match,basin::Mode,basin::Setup;
constexpr float mx=84,my=301,mw=554,mh=55,pitch=65;
enum class Page { home,play,skirmish,story,custom,loading,saving,options,video,sound,keys,moreKeys,
    quit,paused,finished,restart,abandon,field };
inline constexpr int slotCount=4;
enum Binding { repeatKey,loopKey,attack,hold,cancel,selectAll,pause,rateKey,replayKey,saveKey,loadKey,barsKey,bindCount };
inline constexpr std::array<SDL_Keycode,bindCount> defaults{
    SDLK_T,SDLK_C,SDLK_F,SDLK_S,SDLK_X,SDLK_A,SDLK_SPACE,SDLK_TAB,SDLK_F5,SDLK_F6,SDLK_F9,SDLK_V
};
inline constexpr const char* bindNames[]{"BUILD SAME AGAIN","LOOP PRODUCTION","ATTACK MOVE","STOP","CANCEL JOB",
    "SELECT ALL","PAUSE","SPEED","REPLAY","SAVE","LOAD","TOGGLE HEALTH BARS"};
std::string keyName(SDL_Keycode key);
inline constexpr int sizes[][2]{{960,600},{1152,720},{1280,800},{1440,900},{1600,1000},{1920,1080},
    {2560,1440},{3200,1800},{3840,2160}};
inline constexpr int sizeCount=int(std::size(sizes));
// Sizes are meant at 100%. On a scaled desktop the window grows with the
// rest, but never past the room there is on the screen.
struct Desk { float grow=1; int w=1<<20,h=1<<20; };
std::array<int,2> windowSize(int mode,const Desk& desk);
int nextSize(int mode,const Desk& desk);
struct Prefs {
    int speed=1;
    // The window size to use when not in full screen.
    int video=2;
    bool full=false;
    // Layout units per real pixel in percent. Zero follows Windows.
    int size=0;
    bool alwaysBars=true;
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
    basin::ui::Biome biome=basin::ui::Biome::grass;
    Prefs prefs;
    SDL_Window* window=nullptr;
    Setup setup{Mode::skirmish,0,1,5000,2,1};
    int slot=0;
    // For tests. Battles otherwise draw their own number.
    int fixedSeed=0;
    bool backup=false;
    std::array<std::string,slotCount> slots{};
    int rebind=-1;
    Uint64 until=0;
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
    void start(const Setup& next);
    void sandbox(bool saved);
    void enter();
    void leave();
    std::filesystem::path file(int i,bool old=false) const;
    void survey();
    bool save(int i);
    bool load(int i,bool old);
    // Follows the window: how much the layout shows and how large.
    void fit(SDL_Renderer* r);
    // The largest interface this window has room for.
    float most=2.5f;
    basin::ui::Screen screen;
    void settings(int row);
    void storePrefs();
    bool showWindow();
    Desk desk() const;
    void bind(SDL_Keycode code);
    void event(const SDL_Event& event);
    void tick(int pulses=5);
    bool consumeTime(Uint64& debt);
    int rate() const { return page==Page::field?field->rate():0; }
    void draw(SDL_Renderer* r);
};
#ifdef WI_FRONT_TEST
void smoke(SDL_Renderer*);
void reviewField(SDL_Renderer*,const basin::ui::Art&);
void reviewRendering(SDL_Window*,SDL_Renderer*,bool);
#endif
}
