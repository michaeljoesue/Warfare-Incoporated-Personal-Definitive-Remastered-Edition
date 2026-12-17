#include "depot_view.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <utility>

namespace wi::depot::ui {
const char* describe(Result r) {
    switch (r) {
        case Result::ok: return "ORDER ACCEPTED";
        case Result::badSite: return "USE THE HIGHLIGHTED BUILD AREA";
        case Result::duplicate: return "FACTORY ALREADY ORDERED";
        case Result::occupied: return "SITE OCCUPIED";
        case Result::broke: return "NOT ENOUGH AVAILABLE CREDITS";
        case Result::missing: return "COMPLETE THE FACTORY FIRST";
        case Result::full: return "QUEUE LIMIT 50";
        case Result::badRally: return "SET RALLY INSIDE THE BLUE FIELD";
        case Result::empty: return "NO CARGO ON BOARD";
        case Result::offline: return "PROCESSOR OFFLINE";
        case Result::stale: return "NOTHING TO CANCEL";
        default: return "INVALID ORDER";
    }
}

void View::startBase() {
    reset(Trial::shared);
    base=true;
    showLog=false;
    yard=Yard{};
    chosen=Product::scout;
    cursor={-1,-1};
}

void View::submit(Action a) {
    const auto result=yard.send(a);
    if (result==Result::ok && a.act==Act::place) placing.reset();
    if (result==Result::ok && a.act==Act::train) placing.reset();
    tell(describe(result));
}

namespace {
bool checkpoint(Yard& yard,bool write) {
    using Path=std::filesystem::path;
    try {
        std::unique_ptr<char,decltype(&SDL_free)> dir(SDL_GetPrefPath("WI","Foundry"),SDL_free);
        if (!dir) return false;
        const std::string path(dir.get());
        const auto root=std::filesystem::path(std::u8string(path.begin(),path.end()));
        const Path file=root/"t04-yard.sav",tmp=root/"t04-yard.tmp";
        if (write) {
            const auto bytes=yard.save();
            if (bytes.empty()) return false;
            std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
            out<<bytes;
            out.close();
            if (!out) return false;
            std::filesystem::rename(tmp,file);
            return true;
        }
        if (std::filesystem::file_size(file)>2097152) return false;
        std::ifstream in(file,std::ios::binary);
        if (!in) return false;
        const std::string data{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
        return yard.restore(data);
    } catch (const std::exception&) { return false; }
}
}

bool View::baseEvent(const SDL_Event& e) {
    const auto& d=yard.depot();
    SDL_Keycode key=0;
    if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) key=e.key.key;
    if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_MOTION) {
        const bool click=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN;
        const float mx=click?e.button.x:e.motion.x,my=click?e.button.y:e.motion.y;
        cursor={int(std::floor((mx-left)/tile)),int(std::floor((my-top)/tile))};
        if (!click) return true;
        if (showLog && mx>=45 && mx<661 && my>=150 && my<474) { showLog=false; return true; }
        if (e.button.button==SDL_BUTTON_RIGHT) {
            if (placing) { placing.reset(); tell("PLACEMENT CANCELLED"); }
            else if (station(mx,my)==0) submit({Act::truck,Product::silo,{int(Command::deliver),0},selected});
            else submit({Act::rally,Product::scout,cursor});
            return true;
        }
        if (e.button.button!=SDL_BUTTON_LEFT) return true;
        if (mx>=1080 && mx<1404 && my>=buttonTop && my<buttonTop+7*buttonStep) {
            constexpr SDL_Keycode keys[]{SDLK_D,SDLK_W,SDLK_B,SDLK_T,SDLK_Y,SDLK_X,SDLK_C};
            key=keys[int((my-buttonTop)/buttonStep)];
        } else if (placing) {
            if (cursor.x>=0 && cursor.x<30 && cursor.y>=0 && cursor.y<16)
                submit({Act::place,*placing,cursor});
            return true;
        } else {
            for (int i=0;i<2;++i) {
                const auto p=position(d,i);
                if (std::hypot(mx-p.x,my-p.y)<22.f) selected=i;
            }
            return true;
        }
    }
    if (!key) return true;
    if (key==SDLK_ESCAPE && placing) { placing.reset(); tell("PLACEMENT CANCELLED"); return true; }
    if (key==SDLK_F1 || key==SDLK_F2 || key==SDLK_ESCAPE || key==SDLK_SPACE || key==SDLK_TAB) return false;
    if (key==SDLK_R || key==SDLK_F3) startBase();
    if (key==SDLK_1 || key==SDLK_2) selected=key==SDLK_1?0:1;
    if (key==SDLK_D || key==SDLK_W || key==SDLK_B) {
        placing=key==SDLK_D?Product::generator:key==SDLK_W?Product::silo:Product::factory;
        expires=0;
    }
    if (key==SDLK_L) showLog=!showLog;
    if (key==SDLK_G) submit({Act::gate});
    if (key==SDLK_H) submit({Act::dockGate});
    if (key==SDLK_P) submit({Act::grid});
    if (key==SDLK_A || key==SDLK_S)
        submit({Act::truck,Product::silo,{int(key==SDLK_A?Command::automatic:Command::stop),0},selected});
    if (key==SDLK_T || key==SDLK_Y) {
        chosen=key==SDLK_T?Product::scout:Product::tank;
        const auto mods=e.type==SDL_EVENT_KEY_DOWN?e.key.mod:SDL_GetModState();
        submit({Act::train,chosen,{},(mods&SDL_KMOD_SHIFT)?5:1});
    }
    if (key==SDLK_V) submit({Act::repeat,yard.repeating()?yard.repeatingKind():chosen});
    if (key==SDLK_X) {
        const auto& q=yard.queue();
        if (!q.empty()) submit({Act::cancelUnit,Product::silo,{},q.front().id});
        else tell("QUEUE EMPTY");
    }
    if (key==SDLK_C) {
        for (auto it=yard.buildings().rbegin();it!=yard.buildings().rend();++it)
            if (!it->ready()) { submit({Act::cancelSite,Product::silo,{},it->id}); return true; }
        tell("NO ACTIVE BUILD");
    }
    if (key==SDLK_F6) tell(checkpoint(yard,true)?"CHECKPOINT SAVED":"SAVE FAILED");
    if (key==SDLK_F9) {
        if (checkpoint(yard,false)) {
            paused=true; placing.reset(); selected=0; tell("RESTORED   /   SPACE TO RESUME");
        } else tell("NO VALID CHECKPOINT");
    }
    return true;
}
}
