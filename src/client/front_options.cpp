#include "front.hpp"
#include "render_panel.inc"
#include <fstream>
#include <algorithm>
#include <set>
#include <utility>

namespace wi::ui {
namespace {
using std::to_string;
bool legacyKey(SDL_Keycode k) {
    return (k>=SDLK_A && k<=SDLK_Z) || (k>=SDLK_F1 && k<=SDLK_F12) ||
        k==SDLK_SPACE || k==SDLK_TAB || k==SDLK_BACKSPACE || k==SDLK_DELETE ||
        k==SDLK_COMMA || k==SDLK_PERIOD || k==SDLK_SLASH || k==SDLK_MINUS || k==SDLK_EQUALS;
}
bool allowed(SDL_Keycode k) {
    if (!legacyKey(k)) return false;
    if (k>=SDLK_F1 && k<=SDLK_F12) return k==SDLK_F5 || k==SDLK_F6 || k==SDLK_F9;
    for (SDL_Keycode fixed:{SDLK_J,SDLK_R,SDLK_P,SDLK_G,SDLK_H,SDLK_D,SDLK_M,SDLK_PERIOD,SDLK_BACKSPACE})
        if (k==fixed) return false;
    return true;
}
bool parse(std::istream& file,Prefs& p) {
    std::string id;
    if (!(file>>id>>p.speed)) return false;
    int skip=0;
    // The second format had four switches and a key delay that are gone.
    if (id=="WI-FRONT-2") { if (!(file>>skip>>skip>>skip>>skip>>p.video>>skip)) return false; }
    else if (id=="WI-FRONT-3") { if (!(file>>p.video)) return false; }
    else if (id=="WI-FRONT-4") { if (!(file>>p.video>>p.size)) return false; }
    else if (id=="WI-FRONT-5") { if (!(file>>p.video>>p.full>>p.size)) return false; }
    else if (id=="WI-FRONT-7") {
        int lighting;
        if (!(file>>p.video>>p.full>>p.size>>p.alwaysBars>>lighting) || lighting<0 || lighting>2) return false;
        p.lighting=lighting==2?basin::ui::LightMode::shadows:basin::ui::LightMode::dynamic;
        id="WI-FRONT-6"; // Same key and audio layout.
    } else if (id!="WI-FRONT-6" || !(file>>p.video>>p.full>>p.size>>p.alwaysBars)) return false;
    // Full screen used to be one more window size.
    if (id!="WI-FRONT-5" && id!="WI-FRONT-6" && p.video==6) { p.full=true; p.video=2; }
    if (p.video<0 || p.video>=sizeCount || p.size<0 || p.size>300 || p.size%25 ||
        (p.speed!=1 && p.speed!=2 && p.speed!=4 && p.speed!=8)) return false;
    std::set<SDL_Keycode> used;
    for (int i=0;i<bindCount;++i) {
        auto& code=p.key[i];
        if (i==barsKey && id!="WI-FRONT-6") {
            // Preserve every old assignment, including a custom V.
            for (auto candidate:{SDLK_V,SDLK_L,SDLK_K,SDLK_Y,SDLK_U,SDLK_I,SDLK_O,SDLK_Q,SDLK_W,SDLK_E,SDLK_N,SDLK_Z})
                if (!used.count(candidate)) { code=candidate; break; }
        } else if (!(file>>code)) return false;
        if (!legacyKey(code) || !used.insert(code).second) return false;
    }
    // Migrate only conflicting shortcuts. Keep video, audio and other keys.
    for (int i=0;i<bindCount;++i) if (!allowed(p.key[i])) {
        auto key=defaults[i];
        if (used.count(key)) for (auto candidate:defaults)
            if (!used.count(candidate)) { key=candidate; break; }
        used.insert(key);
        p.key[i]=key;
    }
    for (auto& gain:p.gain) if (!(file>>gain) || gain<0 || gain>100 || gain%25) return false;
    file>>std::ws;
    return file.eof();
}
}
std::string keyName(SDL_Keycode key) {
    if (key>=SDLK_A && key<=SDLK_Z) return std::string(1,char('A'+key-SDLK_A));
    if (key>=SDLK_F1 && key<=SDLK_F12) return "F"+to_string(1+key-SDLK_F1);
    if (key==SDLK_SPACE) return "SPACE";
    if (key==SDLK_TAB) return "TAB";
    if (key==SDLK_BACKSPACE) return "BKSP";
    if (key==SDLK_DELETE) return "DEL";
    return std::string(1,char(key));
}
Front::Front(std::filesystem::path where):folder(std::move(where)) {
    std::filesystem::create_directories(folder);
    std::ifstream file(folder/"front.ini");
    Prefs p;
    if (parse(file,p)) prefs=p;
    std::ifstream display(folder/"render.ini");
    std::uint64_t bits;
    std::string name,extra;
    if (display>>name>>bits && name=="WI-RENDER-1" && !(bits&~basin::ui::R2::permanent) && !(display>>extra))
        review.options.off=bits;
}
void Front::storePrefs() {
    try {
        const auto& p=prefs;
        std::ofstream file(folder/"front.new",std::ios::trunc);
        file<<"WI-FRONT-7 "<<p.speed<<" "<<p.video<<" "<<p.full<<" "<<p.size<<" "<<p.alwaysBars<<" "<<int(p.lighting);
        for (auto code:p.key) file<<" "<<code;
        for (auto gain:p.gain) file<<" "<<gain;
        file<<"\n";
        file.close();
        if (!file) { tell("SETTINGS NOT SAVED"); return; }
        std::filesystem::rename(folder/"front.new",folder/"front.ini");
    } catch (...) { tell("SETTINGS NOT SAVED"); }
}
std::array<int,2> windowSize(int mode,const Desk& desk) {
    return {std::min(int(sizes[mode][0]*desk.grow),desk.w),std::min(int(sizes[mode][1]*desk.grow),desk.h)};
}
// The next size with room for all of it, then the smallest again.
int nextSize(int mode,const Desk& desk) {
    const int next=mode+1;
    return next<sizeCount && sizes[next][0]*desk.grow<=desk.w && sizes[next][1]*desk.grow<=desk.h?next:0;
}
Desk Front::desk() const {
    Desk d;
    if (!window) return d;
    d.grow=std::max(1.f,SDL_GetWindowDisplayScale(window)/std::max(.1f,SDL_GetWindowPixelDensity(window)));
    SDL_Rect room{};
    // The title bar needs a strip of its own.
    if (const auto on=SDL_GetDisplayForWindow(window);on && SDL_GetDisplayUsableBounds(on,&room) && room.w>640 && room.h>480) {
        d.w=room.w; d.h=room.h-int(32*d.grow);
    }
    return d;
}
bool Front::showWindow() {
    if (!window) return false;
    if (prefs.full) return SDL_SetWindowFullscreen(window,true);
    if (SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN) {
        if (!SDL_SetWindowFullscreen(window,false)) return false;
        SDL_SyncWindow(window);
    }
    if (SDL_GetWindowFlags(window)&SDL_WINDOW_MAXIMIZED) { SDL_RestoreWindow(window); SDL_SyncWindow(window); }
    const auto [w,h]=windowSize(prefs.video,desk());
    if (!SDL_SetWindowSize(window,w,h)) return false;
    // A window that grew keeps its title bar and edges on the screen.
    SDL_SyncWindow(window);
    const auto on=SDL_GetDisplayForWindow(window);
    SDL_SetWindowPosition(window,SDL_WINDOWPOS_CENTERED_DISPLAY(on),SDL_WINDOWPOS_CENTERED_DISPLAY(on));
    return true;
}
void Front::bind(SDL_Keycode code) {
    if (code==SDLK_ESCAPE) { rebind=-1; return; }
    if (!allowed(code)) { tell("RESERVED OR UNSUPPORTED KEY"); return; }
    const auto found=std::find(prefs.key.begin(),prefs.key.end(),code);
    const bool swapped=found!=prefs.key.end() && *found!=prefs.key[rebind];
    if (swapped) *found=prefs.key[rebind];
    prefs.key[rebind]=code;
    rebind=-1;
    storePrefs();
    tell(swapped?"KEYS SWAPPED":"KEY ASSIGNED");
}
std::vector<std::string> Front::menu() const {
    std::vector<std::string> m;
    switch (page) {
        case Page::home: return {"PLAY","LOAD SAVED GAME","OPTIONS","REPLAYS","EXIT"};
        case Page::replays: {
            const int start=libraryPage*perPage;
            for (int i=start;i<std::min(start+perPage,int(library.size()));++i)
                m.push_back(library[i].date.substr(13,5)+"  "+library[i].title);
            if (libraryPage) m.push_back("PREVIOUS PAGE");
            if (start+perPage<int(library.size())) m.push_back("NEXT PAGE");
            break;
        }
        case Page::field: return {};
        case Page::play: m={"SKIRMISH","STORY MISSIONS","CUSTOM MISSIONS","SANDBOX   /   FREE PLAY"}; break;
        case Page::skirmish: {
            m={"START","DELTA REACH","GLACIER PASS","EMBER BASIN",to_string(setup.funds),
               setup.fog==2?"CLASSIC":"MODERN",setup.growth==0?"OFF":setup.growth==1?"100 SEC":"200 SEC",
               basin::levelNames[setup.level]};
            for (const auto& p:setup.seats) {
                m.push_back(p.role==basin::human?"PLAYER":p.role==basin::computer?"CPU":"CLOSED");
                m.push_back(p.role==basin::computer?basin::levelNames[p.skill<0?setup.level:p.skill]:"-");
                m.push_back(basin::colorNames[p.color]);
                m.push_back(p.team?"T"+to_string(p.team):"SOLO");
                m.push_back(to_string(1+p.spawn));
            }
            break;
        }
        case Page::story: case Page::custom: break;
        case Page::loading: case Page::saving:
            for (int i=0;i<slotCount;++i) m.push_back(to_string(i+1)+"   "+slots[i]);
            if (page==Page::loading) { m.push_back("SANDBOX SAVE"); m.push_back(backup?"SHOW CURRENT SAVES":"SHOW PREVIOUS SAVES"); }
            break;
        case Page::paused: return {"RESUME","SAVE GAME","LOAD SAVED GAME","OPTIONS","FIELD GUIDE","RESTART","MAIN MENU"};
        case Page::finished: return {"PLAY AGAIN","LOOK AT THE FIELD","WATCH THE REPLAY","MAIN MENU"};
        case Page::restart: m={"START OVER"}; break;
        case Page::abandon: m={"LEAVE WITHOUT SAVING"}; break;
        case Page::quit: m={"EXIT GAME"}; break;
        case Page::options:
            m={"DISPLAY","AUDIO MIXER","KEY BINDINGS","STARTING SPEED   /   "+to_string(prefs.speed)+"X"}; break;
        case Page::video: {
            const auto real=windowSize(prefs.video,desk());
            m={std::string("FULL SCREEN   /   ")+(prefs.full?"ON":"OFF"),
               "WINDOW SIZE   /   "+to_string(real[0])+" X "+to_string(real[1]),
               "INTERFACE SIZE   /   "+(prefs.size?to_string(prefs.size)+"%":std::string("AUTOMATIC")),
               std::string("ALWAYS SHOW HP BARS   /   ")+(prefs.alwaysBars?"ON":"OFF"),
               std::string("LIGHTING   /   ")+basin::ui::modeLabel(prefs.lighting),
               "T07   /   RENDERING     CTRL F8"}; break;
        }
        case Page::sound: {
            const char* names[]{"MASTER","INTERFACE","BATTLE","ORDERS","ALERTS","MUSIC"};
            for (int i=0;i<6;++i) m.push_back(std::string(names[i])+"   /   "+to_string(prefs.gain[i])+"%");
            break;
        }
        case Page::keys: case Page::moreKeys:
            for (int i=page==Page::keys?0:6;i<(page==Page::keys?6:bindCount);++i)
                m.push_back(std::string(bindNames[i])+"   /   "+(rebind==i?"PRESS KEY":hot(i)));
            m.push_back(page==Page::keys?"MORE KEYS":"RESET ALL BINDINGS");
    }
    m.push_back("BACK");
    return m;
}
void Front::settings(int i) {
    if (page==Page::options) {
        if (i<3) { visit(i==0?Page::video:i==1?Page::sound:Page::keys); return; }
        prefs.speed=prefs.speed==8?1:prefs.speed*2;
    } else if (page==Page::video) {
        if (i==5) { openPanel(); return; }
        if (i==4) prefs.lighting=basin::ui::nextLighting(prefs.lighting);
        else if (i==3) prefs.alwaysBars=!prefs.alwaysBars;
        else if (i==2) {
            // Only sizes that make a difference in this window.
            const int next=prefs.size?prefs.size+25:75;
            prefs.size=next>250 || next>most*100?0:next;
        } else {
            const auto before=prefs;
            if (i==0) prefs.full=!prefs.full;
            else { prefs.video=nextSize(prefs.video,desk()); prefs.full=false; }
            if (!showWindow()) { prefs=before; showWindow(); tell("DISPLAY UNAVAILABLE"); return; }
        }
    } else if (page==Page::sound) {
        prefs.gain[i]=(prefs.gain[i]+25)%125;
    } else {
        if (i==6 && page==Page::keys) { visit(Page::moreKeys); return; }
        if (i==bindCount-6 && page==Page::moreKeys) prefs.key=defaults;
        else { rebind=page==Page::keys?i:6+i; until=0; return; }
    }
    storePrefs();
}
}
