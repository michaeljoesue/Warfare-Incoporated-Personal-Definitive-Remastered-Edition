#include "wi/match.hpp"
#include <algorithm>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace wi::basin {
namespace {
constexpr int sq(int v) { return v*v; }
void seam(World& w,int x,int y) {
    for (int j=-2;j<=2;++j) for (int i=-3;i<=3;++i)
        if (const int p=cell(x+i,y+j);valid(p) && i*i+2*j*j<=7 && !w.rock[p]) w.paint(p,50);
}
// One long ridge between two bases, with a pass to the north, one to the
// south and a notch in the middle. East mirrors west.
void crossing(World& w) {
    for (int x=0;x<32;++x) for (int y=0;y<height;++y) {
        const int bend=(y/5)%3;
        const bool ridge=x>=29-bend && x<=31 && !(y>=12 && y<=18) && !(y>=45 && y<=51) && !(y>=30 && y<=32);
        const bool spur=(x>=18 && x<=20 && y>=20 && y<=27) || (x>=18 && x<=20 && y>=36 && y<=43);
        const bool knoll=sq(x-12)+sq(y-4)<7 || sq(x-12)+sq(y-60)<7 || sq(x-24)+sq(y-5)<6 || sq(x-24)+sq(y-58)<6;
        if (ridge || spur || knoll) { w.paint(cell(x,y),-1); w.paint(cell(63-x,y),-1); }
    }
    for (const auto& [x,y]:{std::pair{5,22},{5,41},{13,12},{13,51},{24,15},{24,48},{24,31}}) { seam(w,x,y); seam(w,63-x,y); }
}
int put(World& w,int side,int kind,int x,int y) {
    const int id=w.spawn(side,kind,cell(x,y));
    if (!id) throw std::logic_error("blocked start");
    if (kind==bullpup) w.get(id)->action=seek;
    return id;
}
}
Match Match::begin(const Setup& s,const std::filesystem::path& maps) {
    Match m;
    m.setup=s;
    auto& w=m.world;
    if (s.mode==Mode::sandbox) { w=World::start(s.map); return m; }
    if (s.mode!=Mode::skirmish || s.map<0 || s.map>=fields || s.level<0 || s.level>=levels || s.seed<1 || s.fog<1 || s.fog>2)
        throw std::invalid_argument("match setup");
    m.cpu.level=s.level; m.cpu.random=std::uint32_t(s.seed)*2654435761u|1u;
    if (s.fourWay()) {
        if (!readMap(maps/"FourRivers.map",w) || w.sides()!=4) throw std::runtime_error("FourRivers.map");
        for (int i=0;i<4;++i) {
            const auto* yard=w.get(w.first(i,hq));
            if (!yard || yard->pos!=riverStart[i]) throw std::runtime_error("FourRivers.map start");
        }
        for (int i=0;i<2;++i) {
            auto& ai=m.rivals[i];
            ai.side=i+2; ai.level=s.level; ai.builds=true;
            ai.random=(m.cpu.random^((i+1)*2246822519u))|1u;
        }
    } else if (s.map) w=World::start(s.map-1);
    else {
        w=World::start(2);
        crossing(w);
        put(w,0,hq,4,30);
        put(w,1,hq,width-4-spec[hq].w,30);
    }
    w.regrowth=1;
    for (auto& t:w.team) t.credits=s.funds;
    m.cpu.builds=true;
    // Outposts start complete. The empty map waits for what the player puts there.
    if (s.map<2) for (int side=0;side<2;++side) {
        const auto* base=w.get(w.first(side,hq));
        const int x=side?col(base->pos)-2:col(base->pos)+4,y=row(base->pos);
        put(w,side,eagle,x,y); put(w,side,guard,x,y+1); put(w,side,guard,x,y-1);
    }
    w.fog=s.fog;
    m.survey();
    w.settle();
    return m;
}
void Match::survey() {
    for (int side=0;side<world.sides();++side) if (const auto* base=world.get(world.first(side,hq))) {
        const int x=col(base->pos),y=row(base->pos);
        for (int p=0;p<tiles;++p) {
            const bool known=setup.fourWay()?sq(2*(col(p)-x)-3)+sq(2*(row(p)-y)-3)<=sq(30):
                                             sq(col(p)-x-1)+sq(row(p)-y)<=sq(15);
            if (known) world.sight[p]|=1<<side;
        }
    }
    world.reveal();
}
std::string Match::title() const {
    return setup.mode==Mode::sandbox?"BASIN":fieldNames[setup.map];
}
void Match::step() {
    news.clear();
    const int previous=world.eliminated;
    world.step();
    if (free() || world.result) return;
    if (world.active(1)) cpu.think(world);
    if (setup.fourWay()) {
        for (auto& ai:rivals) if (world.active(ai.side)) ai.think(world);
        for (int i=1;i<4;++i) if ((world.eliminated^previous)&(1<<i))
            news.push_back(std::string(riverColors[i])+" ELIMINATED");
    }
}

namespace {
std::uint32_t digest(const std::string& s) {
    std::uint32_t v=2166136261u;
    for (unsigned char c:s) v=(v^c)*16777619u;
    return v;
}
// Everything but the world, as plain numbers.
template<class C,class F> void commanderNumbers(C& c,F visit) {
    int builds=c.builds;
    visit(builds); visit(c.side); visit(c.level); visit(c.random);
    if constexpr (!std::is_const_v<C>) c.builds=builds!=0;
    for (auto* v:{&c.phase,&c.stage,&c.target,&c.since,&c.nextRaid,&c.waves,&c.broken,&c.scout,&c.infantry,&c.vehicles}) visit(*v);
    int n=int(c.raid.size()),k=int(c.known.size());
    visit(n); visit(k);
    if (n<0 || n>limit || k<0 || k>tiles) throw std::runtime_error("match sizes");
    if constexpr (!std::is_const_v<C>) { c.raid.resize(std::size_t(n)); c.known.resize(std::size_t(k)); }
    for (auto& v:c.raid) visit(v);
    for (auto& v:c.known) { visit(v.pos); visit(v.kind); visit(v.id); }
}
// MATCH-1 saves also carried 20 numbers for story missions. A skirmish
// never set them, so they are read back as zeros and dropped.
constexpr int missionNumbers=20;
template<class M,class F> void numbers(M& m,F visit,bool legacy=false) {
    int mode=int(m.setup.mode);
    visit(mode); visit(m.setup.map); visit(m.setup.level); visit(m.setup.funds); visit(m.setup.fog); visit(m.setup.seed);
    if constexpr (!std::is_const_v<M>) m.setup.mode=Mode(mode);
    commanderNumbers(m.cpu,visit);
    if (m.setup.fourWay()) for (auto& ai:m.rivals) commanderNumbers(ai,visit);
    if (legacy) for (int i=0;i<missionNumbers;++i) {
        int unused=0; visit(unused);
        if (unused) throw std::runtime_error("mission save");
    }
}
bool sane(const Match& m) {
    const auto& s=m.setup;
    if (s.mode!=Mode::skirmish || s.map<0 || s.map>=fields ||
        s.level<0 || s.level>=levels || s.fog<1 || s.fog>2 || s.seed<1 || s.funds<0 || s.funds>1000000) return false;
    if (m.world.sides()!=(s.fourWay()?4:2)) return false;
    for (int side=1;side<m.world.sides();++side) {
        const auto& c=side==1?m.cpu:m.rivals[side-2];
        if (c.level!=s.level || c.side!=side || !c.random || c.phase<0 || c.phase>2 ||
            (c.stage!=-1 && !valid(c.stage)) || (c.target!=-1 && !valid(c.target)) ||
            (s.fourWay() && !c.builds)) return false;
        for (const auto& k:c.known) if (!valid(k.pos) || k.kind<hrc || k.kind>=count || k.id<0) return false;
        for (int v:{c.since,c.nextRaid,c.waves,c.broken,c.scout,c.infantry,c.vehicles}) if (v<0) return false;
    }
    return true;
}
std::string encodeAs(const Match& m,bool legacy) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    numbers(m,[&](auto v){ out<<v<<' '; },legacy);
    const auto body=out.str()+"\n"+encode(m.world);
    return std::string(legacy?"MATCH-1 ":"MATCH-2 ")+std::to_string(digest(body))+"\n"+body;
}
}
std::string encode(const Match& m) { return encodeAs(m,false); }
bool decode(const std::string& bytes,Match& out) {
    try {
        const auto a=bytes.find('\n'),b=a==std::string::npos?a:bytes.find('\n',a+1);
        if (b==std::string::npos || a>32) return false;
        const std::string sum=" "+std::to_string(digest(bytes.substr(a+1)));
        const bool legacy=bytes.substr(0,a)=="MATCH-1"+sum;
        if (!legacy && bytes.substr(0,a)!="MATCH-2"+sum) return false;
        Match m;
        std::istringstream in(bytes.substr(a+1,b-a-1));
        in.imbue(std::locale::classic());
        int mode=-1;
        if (!(in>>mode) || mode<0 || mode>int(Mode::skirmish)) return false;
        in.seekg(0);
        numbers(m,[&](auto& v){ if (!(in>>v)) throw std::runtime_error("match numbers"); },legacy);
        if (!decode(bytes.substr(b+1),m.world) || !sane(m) || encodeAs(m,legacy)!=bytes) return false;
        out=std::move(m); return true;
    } catch (const std::exception&) { return false; }
}
bool read(const std::filesystem::path& file,Match& m) {
    try {
        const auto n=std::filesystem::file_size(file);
        if (n>2200*1024) return false;
        std::string data(std::size_t(n),'\0');
        std::ifstream src(file,std::ios::binary);
        return src.read(data.data(),std::streamsize(n)) && decode(data,m);
    } catch (...) { return false; }
}
bool write(const std::filesystem::path& file,const Match& m) {
    namespace fs=std::filesystem;
    try {
        auto tmp=file,old=file;
        tmp+=".new"; old+=".bak";
        { std::ofstream out(tmp,std::ios::binary|std::ios::trunc); out<<encode(m); out.close(); if (!out) return false; }
        Match test;
        if (!read(tmp,test) || test!=m) return false;
        if (fs::exists(file) && read(file,test)) fs::copy_file(file,old,fs::copy_options::overwrite_existing);
        fs::rename(tmp,file);
        return true;
    } catch (...) { return false; }
}
}
