#include "front.hpp"
#include <fstream>
#include <algorithm>
#include <set>
#include <utility>

namespace wi::copper::ui {
namespace {
using std::to_string;
bool allowed(SDL_Keycode k) {
    return (k>=SDLK_A && k<=SDLK_Z) || (k>=SDLK_F1 && k<=SDLK_F12) ||
        k==SDLK_SPACE || k==SDLK_TAB || k==SDLK_BACKSPACE || k==SDLK_DELETE ||
        k==SDLK_COMMA || k==SDLK_PERIOD || k==SDLK_SLASH || k==SDLK_MINUS || k==SDLK_EQUALS;
}
std::string toggle(bool b) { return b?"ON":"OFF"; }
std::string videoName(int n) {
    return n==6?"FULLSCREEN":to_string(sizes[n][0])+" X "+to_string(sizes[n][1]);
}
bool parse(std::istream& file,Prefs& p) {
    std::string id;
    if (!(file>>id>>p.speed>>p.contrast>>p.bars) || (p.speed!=1 && p.speed!=2 && p.speed!=4)) return false;
    if (id=="WI-FRONT-1") {
        bool alternate=false;
        if (!(file>>alternate>>p.addKeys)) return false;
        if (alternate) { p.key[train]=SDLK_E; p.key[attack]=SDLK_Z; }
    } else if (id=="WI-FRONT-2" || id=="WI-FRONT-3") {
        if (!(file>>p.addKeys>>p.bigPointer>>p.video>>p.repeat) ||
            p.video<0 || p.video>6 || (p.repeat!=300 && p.repeat!=450 && p.repeat!=600)) return false;
        std::set<SDL_Keycode> used;
        for (auto& code:p.key) if (!(file>>code) || !allowed(code) || !used.insert(code).second) return false;
        for (auto& gain:p.gain) if (!(file>>gain) || gain<0 || gain>100 || gain%25) return false;
        if (id=="WI-FRONT-3") {
            int theme=0;
            if (!(file>>theme) || theme<0 || theme>2) return false;
            p.theme=land::Theme(theme);
        }
    } else return false;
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
    if (const auto* base=SDL_GetBasePath()) {
        const std::string utf8(base);
        samplePath=std::filesystem::path(std::u8string(utf8.begin(),utf8.end()))/"Terrain-Example";
    }
    std::ifstream file(folder/"front.ini");
    Prefs p;
    if (parse(file,p)) prefs=p;
    pendingMode=prefs.video;
}
void Front::storePrefs() {
    try {
        const auto& p=prefs;
        std::ofstream file(folder/"front.new",std::ios::trunc);
        file<<"WI-FRONT-3 "<<p.speed<<" "<<p.contrast<<" "<<p.bars<<" "<<p.addKeys<<" "
            <<p.bigPointer<<" "<<p.video<<" "<<p.repeat;
        for (auto code:p.key) file<<" "<<code;
        for (auto gain:p.gain) file<<" "<<gain;
        file<<" "<<int(p.theme)<<"\n";
        file.close();
        if (!file) { tell("SETTINGS NOT SAVED"); return; }
        std::filesystem::rename(folder/"front.new",folder/"front.ini");
    } catch (...) { tell("SETTINGS NOT SAVED"); }
}
bool Front::setVideo(int value) {
    if (!window || value<0 || value>6) return false;
    drag=false; shown={}; ridge.shown={};
    if (value==6) return SDL_SetWindowFullscreen(window,true);
    if ((SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN) && !SDL_SetWindowFullscreen(window,false)) return false;
    return SDL_SetWindowSize(window,sizes[value][0],sizes[value][1]);
}
void Front::cancelPreview() {
    deadline=0;
    pendingMode=prefs.video;
    if (!setVideo(prefs.video)) { prefs.video=pendingMode=2; setVideo(2); }
    back();
    tell("DISPLAY RESTORED");
}
void Front::expire(Uint64 now) {
    if (page==Page::confirm && now>=deadline) cancelPreview();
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
std::string Front::terrainLabel() const {
    constexpr const char* labels[]{"TEMPERATE","SNOW","DESERT"};
    return std::string("TERRAIN   /   ")+labels[int(prefs.theme)];
}
void Front::cycleTerrain() {
    prefs.theme=land::Theme((int(prefs.theme)+1)%3);
    storePrefs();
}
void Front::settingsMenu(Menu& m) const {
    if (page==Page::options) {
        m.add("DISPLAY AND ACCESSIBILITY");
        m.add("AUDIO MIXER");
        m.add("KEY BINDINGS");
        m.add("DEFAULT SPEED   /   "+to_string(prefs.speed)+"X");
        m.add("MERGE GROUPS   /   "+toggle(prefs.addKeys));
        m.add("DOUBLE TAP   /   "+to_string(prefs.repeat)+" MS");
    } else if (page==Page::video) {
        m.add("MODE   /   "+videoName(pendingMode));
        m.add("TEST DISPLAY   /   12 SEC");
        m.add("HIGH CONTRAST   /   "+toggle(prefs.contrast));
        m.add("HEALTH BARS   /   "+toggle(prefs.bars));
        m.add("POINTER GUIDE   /   "+toggle(prefs.bigPointer));
        m.add(terrainLabel());
    } else if (page==Page::confirm) {
        m.add("KEEP DISPLAY");
        m.add("RESTORE PREVIOUS");
    } else if (page==Page::sound) {
        const char* names[]{"MASTER","INTERFACE","BATTLE","ORDERS","ALERTS","MUSIC"};
        for (int i=0;i<6;++i) m.add(std::string(names[i])+"   /   "+to_string(prefs.gain[i])+"%");
    } else {
        for (int i=page==Page::keys?0:6;i<(page==Page::keys?6:bindCount);++i)
            m.add(std::string(bindNames[i])+"   /   "+(rebind==i?"PRESS KEY":hot(i)));
        m.add(page==Page::keys?"MORE KEYS":"RESET ALL BINDINGS");
    }
}
void Front::settings(int i) {
    if (page==Page::options) {
        if (i==0) { pendingMode=prefs.video; visit(Page::video); return; }
        if (i==1) { visit(Page::sound); return; }
        if (i==2) { visit(Page::keys); return; }
        if (i==3) prefs.speed=prefs.speed==4?1:prefs.speed*2;
        if (i==4) prefs.addKeys=!prefs.addKeys;
        if (i==5) prefs.repeat=prefs.repeat==600?300:prefs.repeat+150;
    } else if (page==Page::video) {
        if (i==0) { pendingMode=(pendingMode+1)%7; return; }
        if (i==1) {
            if (!setVideo(pendingMode)) { setVideo(prefs.video); tell("DISPLAY UNAVAILABLE"); return; }
            deadline=SDL_GetTicks()+12000;
            visit(Page::confirm);
            focus=1;
            return;
        }
        if (i==2) prefs.contrast=!prefs.contrast;
        if (i==3) prefs.bars=!prefs.bars;
        if (i==4) prefs.bigPointer=!prefs.bigPointer;
        if (i==5) { cycleTerrain(); return; }
    } else if (page==Page::confirm) {
        if (i!=0 || SDL_GetTicks()>=deadline) { cancelPreview(); return; }
        prefs.video=pendingMode;
        deadline=0;
        back();
    } else if (page==Page::sound) {
        prefs.gain[i]=(prefs.gain[i]+25)%125;
    } else {
        if (i==6 && page==Page::keys) { visit(Page::moreKeys); return; }
        if (i==5 && page==Page::moreKeys) prefs.key=defaults;
        else { rebind=page==Page::keys?i:6+i; until=0; return; }
    }
    storePrefs();
}
}
