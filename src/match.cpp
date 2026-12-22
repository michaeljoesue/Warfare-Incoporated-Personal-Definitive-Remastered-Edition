#include "wi/match.hpp"
#include <algorithm>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace wi::basin {
namespace {
constexpr int sq(int v) { return v*v; }
void configure(World& w,const Setup& s) {
    if (s.legacy) return;
    for (int side=0;side<w.sides();++side) {
        const auto& p=s.seats[s.seatFor(side)];
        w.banner[side]=paintBase+p.color;
        w.starts[side]=pads[s.map][p.spawn];
        w.alliance[side]=p.team;
    }
}
}
const char* sideName(const World& w,int side) {
    static constexpr const char* old[]{"CYAN","RED","GOLD","VIOLET"};
    if (w.banner[side]>=paintBase) return colorNames[w.banner[side]-paintBase];
    return w.sides()>2?old[side]:side?"EAST":"WEST";
}
int Setup::players() const {
    int n=0;
    for (int i=0;i<capacity();++i) n+=seats[i].role!=closed;
    return n;
}
int Setup::seatFor(int side) const {
    for (int i=0;i<capacity();++i) {
        if (seats[i].role==human && !side) return i;
        if (seats[i].role==computer && side>0 && !--side) return i;
    }
    return -1;
}
int Setup::difficulty(int side) const {
    const int i=seatFor(side);
    return i<0 || seats[i].skill<0?level:seats[i].skill;
}
const char* Setup::problem() const {
    if (mode!=Mode::skirmish || map<0 || map>=(legacy?5:fields) || level<0 || level>=levels ||
        growth<0 || growth>2 || seed<1 || fog<1 || fog>2 || funds<0 || funds>1000000) return "INVALID SETUP";
    int people=0,colors=0,positions=0;
    for (int i=0;i<maxSides;++i) {
        const auto& p=seats[i];
        if (p.role<human || p.role>closed || p.spawn<0 || p.spawn>=(i<capacity()?capacity():maxSides) ||
            p.color<0 || p.color>=8 || p.team<0 || p.team>4 || p.skill< -1 || p.skill>=levels) return "INVALID SLOT";
        if (i>=capacity()) continue;
        people+=p.role==human;
        if (p.role==closed) continue;
        if ((colors&(1<<p.color)) || (positions&(1<<p.spawn))) return "DUPLICATE COLOR OR START";
        colors|=1<<p.color; positions|=1<<p.spawn;
    }
    if (people!=1) return "SELECT ONE PLAYER";
    const int team=seats[seatFor(0)].team;
    for (int i=0;i<capacity();++i)
        if (seats[i].role==computer && (!team || team!=seats[i].team)) return nullptr;
    return "ADD AN OPPOSING COMPUTER";
}
bool battlefield(const std::filesystem::path& maps,int index,World& w) {
    if (index<0 || index>=fields || !readMap(maps/mapFiles[index],w) || w.sides()!=(index?4:2)) return false;
    int bases=0;
    for (const auto& a:w.all) if (a.alive()) {
        if (a.kind!=hq || a.pos!=pads[index][a.side]) return false;
        bases|=1<<a.side;
    }
    return bases==w.sideMask();
}
Match Match::begin(const Setup& s,const std::filesystem::path& maps) {
    Match m;
    m.setup=s;
    auto& w=m.world;
    if (s.mode==Mode::sandbox) { w=World::start(s.map); return m; }
    if (s.legacy || s.problem()) throw std::invalid_argument("match setup");
    if (!battlefield(maps,s.map,w)) throw std::runtime_error(mapFiles[s.map]);
    for (int i=0;i<w.sides();++i) w.erase(w.first(i,hq));
    w.team.resize(s.players());
    w.serial=1; w.bases=0;
    std::fill(w.sight.begin(),w.sight.end(),0);
    configure(w,s);
    for (int side=0;side<w.sides();++side) {
        w.team[side].credits=s.funds;
        if (!w.spawn(side,hq,w.starts[side])) throw std::runtime_error("blocked start");
        if (!side) continue;
        auto& ai=side==1?m.cpu:m.rivals[side-2];
        ai.side=side; ai.level=s.difficulty(side); ai.builds=true;
        ai.random=(std::uint32_t(s.seed)*2654435761u^(side-1)*2246822519u)|1u;
    }
    w.regrowth=s.growth;
    w.fog=s.fog;
    m.survey();
    w.settle();
    return m;
}
void Match::survey() {
    for (int side=0;side<world.sides();++side) if (const auto* base=world.get(world.first(side,hq))) {
        const int x=col(base->pos),y=row(base->pos);
        for (int p=0;p<tiles;++p) {
            // Fifteen tiles around the middle of the 4x4 yard, in half tiles,
            // so mirrored starts reveal the same ground.
            const bool known=sq(2*(col(p)-x)-3)+sq(2*(row(p)-y)-3)<=sq(30);
            if (known) for (int i=0;i<world.sides();++i)
                if (world.allied(side,i)) world.sight[p]|=1<<i;
        }
    }
    world.reveal();
}
std::string Match::title() const {
    return free()?"BASIN":setup.legacy?"LEGACY MATCH":fieldNames[setup.map];
}
void Match::step(Rules rules) {
    news.clear();
    const int previous=world.eliminated;
    world.step(rules);
    if (free() || world.result) return;
    if (world.active(1)) cpu.think(world,rules);
    if (setup.fourWay()) {
        for (int side=2;side<world.sides();++side) if (world.active(side)) rivals[side-2].think(world,rules);
        for (int i=1;i<world.sides();++i) if ((world.eliminated^previous)&(1<<i))
            news.push_back(std::string(sideName(world,i))+" ELIMINATED");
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
template<class M,class F> void numbers(M& m,F visit) {
    int mode=int(m.setup.mode);
    visit(mode); visit(m.setup.map); visit(m.setup.level); visit(m.setup.funds); visit(m.setup.fog); visit(m.setup.seed);
    if constexpr (!std::is_const_v<M>) m.setup.mode=Mode(mode);
    if (!m.setup.legacy) {
        visit(m.setup.growth);
        for (auto& p:m.setup.seats) {
            visit(p.role); visit(p.color); visit(p.spawn); visit(p.team); visit(p.skill);
        }
    }
    commanderNumbers(m.cpu,visit);
    for (int i=2;i<m.setup.players();++i) commanderNumbers(m.rivals[i-2],visit);
}
bool sane(const Match& m) {
    const auto& s=m.setup;
    if (s.problem() || m.world.sides()!=s.players()) return false;
    for (int side=1;side<m.world.sides();++side) {
        const auto& c=side==1?m.cpu:m.rivals[side-2];
        if (c.level!=s.difficulty(side) || c.side!=side || !c.random || c.phase<0 || c.phase>2 ||
            (c.stage!=-1 && !valid(c.stage)) || (c.target!=-1 && !valid(c.target)) ||
            (s.fourWay() && !c.builds)) return false;
        for (const auto& k:c.known) if (!valid(k.pos) || k.kind<hrc || k.kind>=count || k.id<0) return false;
        for (int v:{c.since,c.nextRaid,c.waves,c.broken,c.scout,c.infantry,c.vehicles}) if (v<0) return false;
    }
    return true;
}
}
// Saves from before the removals (agents, R&D, Surveillance, Command
// Center, Replicator) are no longer read.
std::string encode(const Match& m) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    numbers(m,[&](auto v){ out<<v<<' '; });
    const auto body=out.str()+"\n"+encode(m.world);
    return (m.setup.legacy?"MATCH-4 ":"MATCH-5 ")+std::to_string(digest(body))+"\n"+body;
}
bool decode(const std::string& bytes,Match& out) {
    try {
        const auto a=bytes.find('\n'),b=a==std::string::npos?a:bytes.find('\n',a+1);
        if (b==std::string::npos || a>32) return false;
        Match m;
        m.setup.legacy=bytes.starts_with("MATCH-4 ");
        if (bytes.substr(0,a)!=(m.setup.legacy?"MATCH-4 ":"MATCH-5 ")+std::to_string(digest(bytes.substr(a+1)))) return false;
        std::istringstream in(bytes.substr(a+1,b-a-1));
        in.imbue(std::locale::classic());
        int mode=-1;
        if (!(in>>mode) || mode<0 || mode>int(Mode::skirmish)) return false;
        in.seekg(0);
        numbers(m,[&](auto& v){ if (!(in>>v)) throw std::runtime_error("match numbers"); });
        if (!decode(bytes.substr(b+1),m.world) || !sane(m) || encode(m)!=bytes) return false;
        configure(m.world,m.setup);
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
        // Keep the old ruleset's saves separate from the rolling backup.
        for (auto path:{file,old}) if (basin::incompatibleSave(path)) {
            auto archive=path; archive+=".previous";
            if (!fs::exists(archive)) fs::copy_file(path,archive);
        }
        if (fs::exists(file) && read(file,test)) fs::copy_file(file,old,fs::copy_options::overwrite_existing);
        fs::rename(tmp,file);
        return true;
    } catch (...) { return false; }
}
}
