#pragma once
#include "basin_view.hpp"
#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

// The menus around the game, its save slots, and the settings kept between
// sessions.
namespace wi::ui {
using basin::Match,basin::Mode,basin::Setup;
constexpr float mx=84,my=301,mw=554,mh=55,pitch=65;
enum class Page { home,play,skirmish,story,custom,loading,saving,options,video,sound,keys,moreKeys,
    quit,paused,finished,restart,abandon,field,replays };
inline constexpr int slotCount=4;
inline constexpr char duelObjective[]="ELIMINATE ALL ENEMY YARDS AND DOMINIONS";
inline constexpr const char* bindNames[]{"BUILD SAME AGAIN","LOOP PRODUCTION","ATTACK MOVE","STOP","CANCEL JOB",
    "SELECT ALL","PAUSE","SPEED","REPLAY","SAVE","LOAD","TOGGLE HEALTH BARS"};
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
    basin::ui::LightMode lighting=basin::ui::LightMode::shadows;
    std::array<SDL_Keycode,bindCount> key=defaults;
    std::array<int,6> gain{75,50,75,50,75,25};
    bool operator==(const Prefs&) const=default;
};
// Only renderer resources cross the loading screen. Never prime a live
// match, camera, command history or a saved player's simulation.
struct FieldResources {
    basin::ui::Art art;
    basin::ui::Terrain terrain;
    basin::ui::Relight lights;
};
struct Front {
    std::unique_ptr<FieldResources> prepared;
    std::filesystem::path folder;
    Page page=Page::home;
    int focus=0;
    std::vector<std::pair<Page,int>> stack;
    std::unique_ptr<basin::ui::View> field;
    basin::ui::Biome biome=basin::ui::Biome::grass;
    Prefs prefs;
    struct Comparison {
        basin::ui::RenderOptions options;
        basin::ui::LightMode shadows=basin::ui::LightMode::shadows;
    } review,original,reference;
    bool renderPanel=false,hasReference=false;
    int renderTab=0,renderRow=0,capture=0;
    Uint64 lastFrame=0,take=0;
    std::deque<int> frameTimes;
    std::string renderNote;
    void openPanel();
    void panelEvent(const SDL_Event&);
    void panelDraw(SDL_Renderer*);
    void monitor(SDL_Renderer*);
    SDL_Window* window=nullptr;
    Setup setup{Mode::skirmish,0,1,5000,2,1};
    int slot=0;
    std::unique_ptr<basin::World> overview;
    int editing=10,hover=-1;
    void previewMap(int index);
    void lobbyEvent(const SDL_Event&);
    void lobbySelect(int id,int value=-1);
    void lobbyDraw(SDL_Renderer*) const;
    SDL_FRect lobbyRect(int id) const;
    static std::filesystem::path installedMaps();
    // For tests. Battles otherwise draw their own number.
    int fixedSeed=0;
    bool backup=false;
    static constexpr int perPage=5;
    int libraryPage=0;
    std::vector<basin::ui::ReplayEntry> library;
    void playArchive(int index);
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
    void handleFieldRequest();
    bool consumeTime(Uint64& debt);
    template<class Observe> void advanceClock(Uint64 elapsed,int speed,Uint64& debt,Observe observe) {
        if (page==Page::field && field->probe) {
            field->pumpProbe();
            if (!field->playback) handleFieldRequest();
            debt=0; return;
        }
        if (page==Page::field && field->seekGoal>=0) {
            field->pumpSeek(); debt=0; return;
        }
        if (speed<=0 || rate()!=speed) { debt=0; return; }
        // Limit recovery after a stall without limiting normal high-speed
        // play to a fixed number of simulation steps per displayed frame.
        debt+=std::min<Uint64>(elapsed,250000000)*60*speed;
        while (consumeTime(debt)) observe();
    }
    int rate() const { return page==Page::field && !renderPanel?field->rate():0; }
    void draw(SDL_Renderer* r);
};
#ifdef WI_FRONT_TEST
void smoke(SDL_Renderer*);
void reviewLight(SDL_Renderer*,bool);
void reviewYard(SDL_Renderer*,bool);
void reviewStations(SDL_Renderer*,bool,std::unique_ptr<FieldResources>);
void reviewGround(SDL_Renderer*,bool);
void reviewField(SDL_Renderer*,const basin::ui::Art&);
void reviewRendering(SDL_Window*,SDL_Renderer*,bool);
#endif
}
