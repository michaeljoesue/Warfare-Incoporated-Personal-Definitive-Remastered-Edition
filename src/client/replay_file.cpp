#include "basin_view.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace wi::basin::ui {
namespace {
namespace fs=std::filesystem;
using std::to_string;
constexpr auto legacyVersion="WI-REPLAY-1";
constexpr auto version="WI-REPLAY-2";
constexpr std::size_t maxFile=48*1024*1024;
constexpr int maxState=2200*1024;
std::uint32_t checksum(const std::string& s) {
    std::uint32_t sum=2166136261u;
    for (unsigned char c:s) sum=(sum^c)*16777619u;
    return sum;
}
std::string stamp() {
    const auto now=std::chrono::system_clock::now();
    const auto t=std::chrono::system_clock::to_time_t(now);
    std::tm date{};
#ifdef _WIN32
    localtime_s(&date,&t);
#else
    localtime_r(&t,&date);
#endif
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::put_time(&date,"%Y%m%d-%H%M%S");
    return out.str();
}
std::string clockText(int ticks) {
    const int seconds=ticks*2/25;
    return to_string(seconds/60)+(seconds%60<10?":0":":")+to_string(seconds%60);
}
std::string pack(const Match& m) { return m.free()?encode(m.world):encode(m); }
bool unpack(const std::string& s,Match& m) {
    return s.starts_with("BASIN-")?decode(s,m.world):decode(s,m);
}
int mapNumber(const Match& m) { return m.free()?-1:m.setup.legacy?-2:m.setup.map; }
struct Header {
    int map=0,sides=0,start=0,end=0,result=0,theme=0;
    bool read(std::istream& in) {
        if (!(in>>map>>sides>>start>>end>>result>>theme)) return false;
        return map>=-2 && map<fields && sides>=2 && sides<=maxSides &&
            start>=0 && end>start && end<=10000000 && result>=0 && result<=3 && theme>=0 && theme<=2;
    }
};
// Persist the values used by process(), never the SDL union, timestamps,
// scancodes, window handles, typed text or file-drop data.
SDL_Keycode commandKey(SDL_Keycode k) {
    if (k>=SDLK_0 && k<=SDLK_9) return k;
    for (auto code:wi::ui::defaults) if (code==k) return k;
    switch (k) {
        case SDLK_F1: case SDLK_F2: case SDLK_F3: case SDLK_F4: case SDLK_F7:
        case SDLK_F8: case SDLK_F11: case SDLK_F12: case SDLK_ESCAPE: case SDLK_RETURN:
        case SDLK_PERIOD: case SDLK_M: case SDLK_D: case SDLK_R: case SDLK_H:
        case SDLK_P: case SDLK_G: return k;
        default: return SDLK_UNKNOWN;
    }
}
void writeInput(std::ostream& out,const View::Input& c) {
    const auto& e=c.event;
    const int mask=SDL_KMOD_SHIFT|SDL_KMOD_CTRL;
    const int kind=e.type==SDL_EVENT_KEY_DOWN?0:e.type==SDL_EVENT_MOUSE_BUTTON_DOWN?1:
                   e.type==SDL_EVENT_MOUSE_BUTTON_UP?2:e.type==SDL_EVENT_MOUSE_WHEEL?4:3;
    out<<c.time<<' '<<kind<<' '<<(c.modifiers&mask)<<' '<<c.subTick<<' '
       <<c.cam.x<<' '<<c.cam.y<<' '<<c.cam.zoom<<' '<<c.screen.w<<' '<<c.screen.h<<' '<<c.screen.density;
    if (!kind) out<<' '<<commandKey(e.key.key)<<' '<<(e.key.mod&mask)<<' '<<e.key.repeat;
    if (kind==4) out<<' '<<int(e.wheel.y);
    if (kind==1 || kind==2)
        out<<' '<<int(e.button.button)<<' '<<int(e.button.clicks)<<' '<<e.button.x<<' '<<e.button.y;
    out<<'\n';
}
bool readInput(std::istream& in,View::Input& c,bool turns) {
    int kind=0,mod=0;
    const int mask=SDL_KMOD_SHIFT|SDL_KMOD_CTRL;
    if (!(in>>c.time>>kind>>mod>>c.subTick>>c.cam.x>>c.cam.y>>c.cam.zoom
        >>c.screen.w>>c.screen.h>>c.screen.density)) return false;
    if (kind<0 || kind>(turns?4:3) || (mod&~mask) ||
        !(c.subTick>=0 && c.subTick<=1 && c.cam.x>=0 && c.cam.x<=width*tile &&
          c.cam.y>=0 && c.cam.y<=height*tile && c.cam.zoom>=1 && c.cam.zoom<=3 &&
          c.screen.w>=designW && c.screen.w<=65536 && c.screen.h>=designH &&
          c.screen.h<=65536 && c.screen.density>=.0001f && c.screen.density<=16)) return false;
    c.modifiers=SDL_Keymod(mod);
    auto& e=c.event;
    if (!kind) {
        e.type=SDL_EVENT_KEY_DOWN;
        if (!(in>>e.key.key>>mod>>e.key.repeat) || (mod&~mask) || commandKey(e.key.key)!=e.key.key) return false;
        e.key.mod=SDL_Keymod(mod);
    } else if (kind==4) {
        int steps=0;
        if (!(in>>steps) || steps==0 || steps< -3 || steps>3) return false;
        e.type=SDL_EVENT_MOUSE_WHEEL;
        e.wheel.y=float(steps);
        e.wheel.direction=SDL_MOUSEWHEEL_NORMAL;
    } else if (kind==3) e.type=SDL_EVENT_WINDOW_FOCUS_LOST;
    else {
        e.type=kind==1?SDL_EVENT_MOUSE_BUTTON_DOWN:SDL_EVENT_MOUSE_BUTTON_UP;
        int btn=0,clicks=0;
        if (!(in>>btn>>clicks>>e.button.x>>e.button.y) || btn<0 || btn>255 || clicks<0 || clicks>255 ||
            !(std::abs(e.button.x)<=131072 && std::abs(e.button.y)<=131072)) return false;
        e.button.button=Uint8(btn); e.button.clicks=Uint8(clicks);
    }
    return true;
}
}

bool View::saveReplay() const {
    if (spectator || fromFile || playback || !hasReplay()) return false;
    try {
        const auto start=pack(*anchor),end=pack(match);
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out<<mapNumber(match)<<' '<<world.sides()<<' '<<anchor->world.ticks<<' '<<world.ticks<<' '
           <<world.result<<' '<<int(biome)<<'\n';
        out<<int(currentRules)<<' '<<initialSide<<' '<<initialSelection.size();
        for (int id:initialSelection) out<<' '<<id;
        out<<' '<<start.size()<<' '<<end.size()<<' '<<tape.size()<<'\n'<<start<<end<<'\n'
           <<std::setprecision(std::numeric_limits<float>::max_digits10);
        for (const auto& input:tape) writeInput(out,input);
        const auto body=out.str();
        if (body.size()+40>maxFile) return false;
        const auto dir=folder/"replays";
        fs::create_directories(dir);
        const auto name=stamp();
        for (int n=0;n<1000;++n) {
            auto base=name+"-"+to_string(1000+n).substr(1);
            const auto target=dir/(base+".wir"),tmp=dir/(base+".partial");
            if (fs::exists(target) || fs::exists(tmp)) continue;
            std::ofstream file(tmp,std::ios::binary);
            if (!file) return false;
            file<<version<<" "<<to_string(checksum(body))<<"\n"<<body;
            file.close();
            View check(folder);
            std::error_code ec;
            if (file && check.loadReplay(tmp) && check.match==match && *check.anchor==*anchor) {
                fs::rename(tmp,target,ec);
                if (!ec) return true;
            }
            fs::remove(tmp,ec);
            return false;
        }
    } catch (const std::exception&) {}
    return false;
}
bool View::loadReplay(const fs::path& path) {
    if (spectator || anchor || playback) return false;
    try {
        const auto bytes=fs::file_size(path);
        if (!bytes || bytes>maxFile) return false;
        std::ifstream file(path,std::ios::binary);
        std::string data(std::size_t(bytes),'\0');
        if (!file.read(data.data(),std::streamsize(bytes))) return false;
        const auto split=data.find('\n');
        if (split>40) return false;
        const auto body=data.substr(split+1);
        const auto signature=data.substr(0,split),suffix=" "+to_string(checksum(body));
        const bool legacy=signature==legacyVersion+suffix;
        if (!legacy && signature!=version+suffix) return false;
        std::istringstream in(body);
        in.imbue(std::locale::classic());
        Header h;
        int firstSide=0,n=0,a=0,b=0,revision=int(currentRules);
        if (!h.read(in)) return false;
        if (!legacy && (!(in>>revision) || revision<int(Rules::original) || revision>int(currentRules))) return false;
        if (!(in>>firstSide>>n) || firstSide<0 || firstSide>=h.sides || n<0 || n>limit) return false;
        std::vector<int> selection;
        for (int i=0,id=0;i<n;++i) {
            if (!(in>>id) || id<1 || id>10000000 || std::find(selection.begin(),selection.end(),id)!=selection.end()) return false;
            selection.push_back(id);
        }
        std::size_t total=0;
        if (!(in>>a>>b>>total) || in.get()!='\n' || a<1 || b<1 || a>maxState || b>maxState ||
            total>replayLimit || total>bytes/16) return false;
        auto origin=std::make_unique<Match>();
        Match last;
        std::string start(std::size_t(a),'\0'),end(std::size_t(b),'\0');
        if (!in.read(start.data(),a) || !in.read(end.data(),b) ||
            !unpack(start,*origin) || !unpack(end,last) || origin->setup!=last.setup ||
            mapNumber(last)!=h.map || origin->world.sides()!=h.sides || last.world.sides()!=h.sides ||
            origin->world.ticks!=h.start || last.world.ticks!=h.end || last.world.result!=h.result) return false;
        for (int id:selection) {
            const auto* unit=origin->world.get(id);
            if (!unit || unit->side!=firstSide) return false;
        }
        std::vector<Input> commands;
        int tick=h.start;
        for (std::size_t i=0;i<total;++i) {
            Input c{};
            if (!readInput(in,c,!legacy && Rules(revision)>=Rules::clearance) || c.time<tick || c.time>h.end) return false;
            tick=c.time;
            commands.push_back(c);
        }
        in>>std::ws;
        if (!in.eof()) return false;
        if (Rules(revision)<Rules::isolatedSites) {
            for (auto* state:{origin.get(),&last})
                for (auto& actor:state->world.all) actor.legacyConnection=actor.transition!=0;
        }
        anchor=std::move(origin); match=std::move(last); fromFile=true;
        initialSide=firstSide; initialSelection=std::move(selection); tape=std::move(commands);
        biome=Biome(h.theme); rules=Rules(revision); unversioned=legacy;
        return true;
    } catch (const std::exception&) { return false; }
}
std::vector<ReplayEntry> listReplays(const fs::path& folder) {
    std::vector<ReplayEntry> entries;
    std::error_code ec;
    const auto dir=folder/"replays";
    for (fs::directory_iterator it(dir,ec),end; !ec && it!=end; it.increment(ec)) {
        if (it->path().extension()!=".wir" || !it->is_regular_file(ec)) continue;
        const auto name=it->path().stem().u8string();
        if (name.size()!=19 || name[8]!='-' || name[15]!='-' ||
            name.find_first_not_of(u8"0123456789-")!=std::u8string::npos) continue;
        const std::string s(name.begin(),name.end());
        ReplayEntry entry{it->path(),"UNREADABLE REPLAY",s.substr(0,4)+"-"+s.substr(4,2)+"-"+s.substr(6,2)+
            "   "+s.substr(9,2)+":"+s.substr(11,2)+":"+s.substr(13,2),"CHECK FILE OR VERSION",""};
        std::ifstream file(entry.file,std::ios::binary);
        char first[48]{},line[100]{};
        if (file.getline(first,sizeof first) && file.getline(line,sizeof line) &&
            (std::string(first).starts_with(std::string(version)+" ") ||
             std::string(first).starts_with(std::string(legacyVersion)+" "))) {
            std::istringstream in(line);
            Header h;
            if (h.read(in)) {
                const std::string map=h.map==-2?"LEGACY MATCH":h.map<0?"SANDBOX":fieldNames[h.map];
                entry.title=map+"   "+clockText(h.end-h.start);
                const char* result[]{"IN PROGRESS","VICTORY","DEFEAT","DRAW"};
                const char* sandbox[]{"PRACTICE","WEST WON","EAST WON","DRAW"};
                entry.detail=to_string(h.sides)+" SIDES   /   "+(h.map==-1?sandbox[h.result]:result[h.result]);
                entry.start=h.start?"FROM "+clockText(h.start)+"   /   LOADED GAME":"FROM THE BEGINNING";
            }
        }
        entries.push_back(std::move(entry));
    }
    std::sort(entries.begin(),entries.end(),[](const ReplayEntry& a,const ReplayEntry& b){return a.file>b.file;});
    return entries;
}
}
