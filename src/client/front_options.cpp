#include "front.hpp"
#include <fstream>
#include <algorithm>
#include <set>
#include <utility>

namespace wi::ui {
namespace {
using std::to_string;
bool allowed(SDL_Keycode k) {
    return (k>=SDLK_A && k<=SDLK_Z) || (k>=SDLK_F1 && k<=SDLK_F12) ||
        k==SDLK_SPACE || k==SDLK_TAB || k==SDLK_BACKSPACE || k==SDLK_DELETE ||
        k==SDLK_COMMA || k==SDLK_PERIOD || k==SDLK_SLASH || k==SDLK_MINUS || k==SDLK_EQUALS;
}
std::string videoName(int n) {
    return n==6?"FULL SCREEN":to_string(sizes[n][0])+" X "+to_string(sizes[n][1]);
}
bool parse(std::istream& file,Prefs& p) {
    std::string id;
    if (!(file>>id>>p.speed)) return false;
    int skip=0;
    // The second format had four switches and a key delay that are gone.
    if (id=="WI-FRONT-2") { if (!(file>>skip>>skip>>skip>>skip>>p.video>>skip)) return false; }
    else if (id=="WI-FRONT-3") { if (!(file>>p.video)) return false; }
    else if (id!="WI-FRONT-4" || !(file>>p.video>>p.size)) return false;
    if (p.video<0 || p.video>6 || p.size<0 || p.size>300 || p.size%25 ||
        (p.speed!=1 && p.speed!=2 && p.speed!=4 && p.speed!=8)) return false;
    std::set<SDL_Keycode> used;
    for (auto& code:p.key) if (!(file>>code) || !allowed(code) || !used.insert(code).second) return false;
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
    pendingMode=prefs.video;
}
void Front::storePrefs() {
    try {
        const auto& p=prefs;
        std::ofstream file(folder/"front.new",std::ios::trunc);
        file<<"WI-FRONT-4 "<<p.speed<<" "<<p.video<<" "<<p.size;
        for (auto code:p.key) file<<" "<<code;
        for (auto gain:p.gain) file<<" "<<gain;
        file<<"\n";
        file.close();
        if (!file) { tell("SETTINGS NOT SAVED"); return; }
        std::filesystem::rename(folder/"front.new",folder/"front.ini");
    } catch (...) { tell("SETTINGS NOT SAVED"); }
}
bool Front::setVideo(int value) {
    if (!window || value<0 || value>6) return false;
    if (value==6) return SDL_SetWindowFullscreen(window,true);
    if ((SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN) && !SDL_SetWindowFullscreen(window,false)) return false;
    // Sizes are meant at 100%. On a scaled desktop the window grows with the
    // rest, but never past the screen it is on.
    const float density=std::max(.1f,SDL_GetWindowPixelDensity(window));
    const float grow=std::max(1.f,SDL_GetWindowDisplayScale(window)/density);
    int w=int(sizes[value][0]*grow),h=int(sizes[value][1]*grow);
    SDL_Rect room{};
    if (const auto screenId=SDL_GetDisplayForWindow(window);screenId && SDL_GetDisplayUsableBounds(screenId,&room) && room.w>640 && room.h>480) {
        w=std::min(w,room.w); h=std::min(h,room.h-32);
    }
    return SDL_SetWindowSize(window,w,h);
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
std::vector<std::string> Front::menu() const {
    std::vector<std::string> m;
    switch (page) {
        case Page::home: return {"PLAY","LOAD SAVED GAME","OPTIONS","EXIT"};
        case Page::confirm: return {"KEEP DISPLAY","RESTORE PREVIOUS"};
        case Page::field: return {};
        case Page::play: m={"SKIRMISH","STORY MISSIONS","CUSTOM MISSIONS","SANDBOX   /   FREE PLAY"}; break;
        case Page::skirmish:
            m={"START",std::string("MAP   /   ")+basin::fieldNames[setup.map],std::string("COMPUTER   /   ")+basin::levelNames[setup.level],
               "CREDITS   /   "+to_string(setup.funds),std::string("FOG   /   ")+(setup.fog==2?"CLASSIC":"MODERN")}; break;
        case Page::story:
            for (int i=0;i<basin::missions;++i) m.push_back("0"+to_string(i+1)+"   "+basin::mission(i).title);
            m.push_back(std::string("COMPUTER   /   ")+basin::levelNames[setup.level]); break;
        case Page::custom: break;
        case Page::loading: case Page::saving:
            for (int i=0;i<slotCount;++i) m.push_back(to_string(i+1)+"   "+slots[i]);
            if (page==Page::loading) { m.push_back("SANDBOX SAVE"); m.push_back(backup?"SHOW CURRENT SAVES":"SHOW PREVIOUS SAVES"); }
            break;
        case Page::paused: return {"RESUME","SAVE GAME","LOAD SAVED GAME","OPTIONS","FIELD GUIDE","RESTART","MAIN MENU"};
        case Page::finished: {
            const auto& x=field->match;
            const bool next=x.story() && x.world.result==1 && x.setup.map+1<basin::missions;
            return {next?"NEXT MISSION":"PLAY AGAIN",next?"PLAY AGAIN":"LOOK AT THE FIELD","WATCH THE REPLAY","MAIN MENU"};
        }
        case Page::restart: m={"START OVER"}; break;
        case Page::abandon: m={"LEAVE WITHOUT SAVING"}; break;
        case Page::quit: m={"EXIT GAME"}; break;
        case Page::options:
            m={"DISPLAY","AUDIO MIXER","KEY BINDINGS","STARTING SPEED   /   "+to_string(prefs.speed)+"X",
               "INTERFACE SIZE   /   "+(prefs.size?to_string(prefs.size)+"%":std::string("AUTOMATIC"))}; break;
        case Page::video: m={"MODE   /   "+videoName(pendingMode),"TEST DISPLAY   /   12 SEC"}; break;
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
        if (i==0) pendingMode=prefs.video;
        if (i<3) { visit(i==0?Page::video:i==1?Page::sound:Page::keys); return; }
        if (i==3) prefs.speed=prefs.speed==8?1:prefs.speed*2;
        else prefs.size=!prefs.size?75:prefs.size>=250?0:prefs.size+25;
    } else if (page==Page::video) {
        if (i==0) { pendingMode=(pendingMode+1)%7; return; }
        if (!setVideo(pendingMode)) { setVideo(prefs.video); tell("DISPLAY UNAVAILABLE"); return; }
        deadline=SDL_GetTicks()+12000;
        visit(Page::confirm);
        focus=1;
        return;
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
